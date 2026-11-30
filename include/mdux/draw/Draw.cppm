// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-02
//
// MduX — mdux.draw
// Role: Governed-zone fixed-budget draw types: what a frame is, before Vulkan sees it.
// Zone: governed | Alloc: none | Throws: never
// Compliance: ADR-004 Trust zones in C++ (governed zone: std only, no Vulkan, no windowing)
// Compliance: ADR-005 Error handling and exceptions policy (Result-returning, noexcept)
// LLM: Read recipes/shader/mdux-ui/ui.vert beside the UiVertex static_asserts. Changing the 24-byte layout or DrawMode
//      values without the shader corrupts every frame with no compile error.
//
// Part of MduXCore. There is no Vulkan handle, no descriptor, and no device concept anywhere in
// this module - `mdux_verify_trust_zones()` would fail the configure step if there were. A
// `DrawList` is a description of a frame that could equally be rendered by something else,
// inspected by a test, or compared against an expected frame without a GPU present. That is what
// makes #125's headless verification and #126's pixel test possible at all.
//
// ## Fixed budget means the storage is the caller's
//
// A `DrawList` never allocates. It is constructed over spans the caller owns - typically a
// `static` array sized from a budget the `.medui` compiler computed for the screen - and it fails
// explicitly the moment a frame would exceed them. That failure is the point: a UI that silently
// grew its buffers would have a per-frame cost nobody bounded, and on a device the first symptom
// of that is a missed deadline rather than an error.
//
// `reset()` returns the list to empty without touching the storage, so the per-frame cost is a
// few integer stores and nothing else.
//
// ## The vertex layout is shared with the shader, and neither side may drift
//
// `UiVertex` is exactly the 24-byte layout `recipes/shader/mdux-ui/ui.vert` declares. The static
// assertions below pin the size, alignment and every member offset; the shader's own comment
// names the same four fields. There is no mechanism that checks the two automatically - a GLSL
// source is not something this module can read - so the assertions and the paired comments are
// the mechanism, and changing one without the other should be uncomfortable.
//
// `DrawMode`'s values are likewise the shader's `modeSolid` / `modeCoverageR8` constants.

module;

// offsetof is a macro, and `import std;` exports no macros - so the one thing that can pin the
// shader's vertex layout at compile time has to come through the global module fragment.
#include <cstddef>

export module mdux.draw;

import std;
import mdux.core.result;
import mdux.core.units;

export namespace mdux::draw {

/// Which fragment path a primitive takes. The values are the shader's, not an internal
/// enumeration: they are written into the vertex and switched on in `ui.frag`.
enum class DrawMode : std::uint32_t {
    Solid = 0,        ///< the vertex colour, untextured
    CoverageR8 = 1,   ///< the vertex colour masked by an R8 coverage atlas (glyphs, #14)
    SampledRgba = 2,  ///< the vertex colour modulating an RGBA atlas (images, #17)
};

/**
 * @brief One vertex, in the 24-byte layout the MduX UI shaders declare.
 *
 * Positions are in pixels with a top-left origin; the vertex shader converts them once from a
 * push constant, so nothing here depends on the surface the frame will be drawn to.
 */
/**
 * @brief Normalised texture coordinates, in [0, 1].
 *
 * Distinct from `core::Rect` because that is integer pixels and the shader samples with
 * normalised floats - an integer rectangle can express only 0 and 1, so a glyph's atlas slot
 * cannot be written as one. Keeping the two types apart means a caller who reaches for the wrong
 * one gets a compile error rather than a quad sampling far outside the sheet.
 */
struct UvRect {
    float u0{0.0F};
    float v0{0.0F};
    float u1{0.0F};
    float v1{0.0F};

    constexpr bool operator==(const UvRect&) const = default;
};

/**
 * @brief A position in surface pixels, with a fractional part.
 *
 * `core::Rect` is integer, which is the right choice everywhere a rectangle is axis-aligned: an
 * integer coordinate cannot be rounded two ways by two toolchains. A polyline segment is the first
 * primitive in this project that is *not* axis-aligned - its quad's corners are the segment's
 * endpoints displaced along a normal, and that displacement is irrational for all but a handful of
 * slopes. Rounding it to whole pixels would make a 1px stroke jump between one and two pixels wide
 * as the slope changed, which is exactly the artefact a stroke width exists to prevent.
 *
 * So this type exists to carry the one quantity that cannot be integral, and nothing else. It is
 * deliberately not a general "float point": no arithmetic operators, because every computation that
 * produces one belongs to the module that knows what the numbers mean.
 */
struct Point2F {
    float x{0.0F};
    float y{0.0F};

    constexpr bool operator==(const Point2F&) const = default;
};

struct UiVertex {
    float x{0.0F};              ///< offset 0
    float y{0.0F};              ///< offset 4
    float u{0.0F};              ///< offset 8
    float v{0.0F};              ///< offset 12
    std::uint32_t color{0};     ///< offset 16, packed R8G8B8A8 in memory order
    std::uint32_t mode{0};      ///< offset 20, a DrawMode value

    constexpr bool operator==(const UiVertex&) const = default;
};

// The shader's vertex input layout, pinned. A change here that is not matched in
// recipes/shader/mdux-ui/ui.vert produces geometry that is silently wrong rather than a
// diagnostic, which is why these are assertions rather than documentation.
static_assert(sizeof(UiVertex) == 24, "UiVertex must match the shader's 24-byte vertex");
static_assert(alignof(UiVertex) == 4, "UiVertex must be 4-byte aligned, as the shader expects");
static_assert(std::is_trivially_copyable_v<UiVertex>, "UiVertex is memcpy'd into a mapped buffer");
static_assert(offsetof(UiVertex, x) == 0, "position must be at offset 0");
static_assert(offsetof(UiVertex, u) == 8, "uv must be at offset 8");
static_assert(offsetof(UiVertex, color) == 16, "colour must be at offset 16");
static_assert(offsetof(UiVertex, mode) == 20, "mode must be at offset 20");

/// Indices are 16-bit, which caps a list at 65536 vertices. That is a deliberate ceiling rather
/// than an oversight: it halves the index buffer, and a governed screen that needs more than
/// sixteen thousand rectangles in one frame has a budget problem the index width would only hide.
using Index = std::uint16_t;

inline constexpr std::uint32_t maxIndexableVertices = 65536;

/// One recorded draw: a contiguous run of indices, under one clip rectangle.
struct DrawCommand {
    std::uint32_t firstIndex{0};
    std::uint32_t indexCount{0};
    mdux::core::Rect clip{};

    constexpr bool operator==(const DrawCommand&) const = default;
};

/**
 * @brief The ceiling a `DrawList` is built against.
 *
 * Computed once by the `.medui` compiler for a screen (#15) and baked, so the storage a device
 * needs is known before the device runs. Until that compiler exists, a caller states it directly.
 */
struct DrawBudget {
    std::uint32_t maxVertices{0};
    std::uint32_t maxIndices{0};
    std::uint32_t maxCommands{0};

    constexpr bool operator==(const DrawBudget&) const = default;
};

enum class DrawError : std::uint8_t {
    EmptyBudget,             ///< a budget with no room for even one primitive
    BudgetExceedsIndexWidth, ///< maxVertices > maxIndexableVertices, which a 16-bit index cannot address
    StorageTooSmall,         ///< the spans supplied are smaller than the budget claims
    VertexBudgetExceeded,
    IndexBudgetExceeded,
    CommandBudgetExceeded,
    DegenerateRect,          ///< zero or negative width or height
    WrongList,               ///< a rollback marker names a position in a different list, or none
    DegenerateQuad,          ///< a quad's corners enclose no area, or one of them is not finite
    DegenerateShape,         ///< a line, rounded rectangle, border, arc or ring whose parameters, or whose float vertices, describe no area (#397)
    EmptyClip,               ///< a clip that leaves nothing visible: empty, off the surface's origin, or disjoint from the clip in force (#397)
};

[[nodiscard]] std::string_view describe(DrawError error) noexcept;

/// Packs a colour into the 32-bit form the vertex carries, in memory order R, G, B, A.
///
/// Written byte by byte rather than by shifting into a `std::uint32_t`, because the shader reads
/// these four bytes as `R8G8B8A8_UNORM` in *memory* order - a shift-based packing would produce
/// different bytes on a big-endian host, and the whole point of a governed type is that it means
/// the same thing everywhere.
[[nodiscard]] constexpr std::uint32_t packColor(mdux::core::ColorRgba8 color) noexcept {
    // `std::bit_cast` from a four-byte array is what makes the paragraph above true. The obvious
    // `r | g << 8 | b << 16 | a << 24` produces the intended bytes only on a little-endian host;
    // on a big-endian one it reverses them, and the shader would read alpha where it expects red.
    // Constructing the array and reinterpreting it states the memory order directly, and is
    // constexpr, so the packing is fixed at compile time exactly as the shift form was.
    const std::array<std::uint8_t, 4> bytes{color.r, color.g, color.b, color.a};
    return std::bit_cast<std::uint32_t>(bytes);
}

/**
 * @brief Applies a constant opacity to a colour's alpha, as `DrawList::setOpacity()` does.
 *
 * `alpha * opacity / 255`, rounded half up, in integers. Exported so a test or a renderer-side
 * expectation computes the same byte the list writes rather than a float approximation of it: an
 * opacity of 255 returns the colour unchanged and an opacity of 0 returns alpha 0, exactly.
 */
[[nodiscard]] constexpr mdux::core::ColorRgba8 applyOpacity(mdux::core::ColorRgba8 color,
                                                            std::uint8_t opacity) noexcept {
    const std::uint32_t scaled = (static_cast<std::uint32_t>(color.a) * opacity) + 127U;
    color.a = static_cast<std::uint8_t>(scaled / 255U);
    return color;
}

/**
 * @brief The most one primitive can take from a `DrawBudget`.
 *
 * This is where the cost model of #388's H2 (ADR-026 AC-03) reads a primitive's price: one constant
 * per primitive below, each a function of nothing but the primitive's kind, and each a ceiling the
 * primitive's own unit test proves is met exactly on its worst case. A component states its cost as
 * a sum of these, which is why the constants are `constexpr` in the governed module rather than a
 * table in a document - the compiler and the runtime then read one number, not two copies of it.
 *
 * Every tessellated primitive is refused as `DegenerateShape` when its vertices, once converted to
 * float, cover no area at all - a 1 px line at y = 1e8, where float's spacing is 8 px, is a valid
 * request that no float vertex can draw. A primitive is recorded only if it draws something.
 *
 * `commands` is at most one for every primitive, and it is charged only when the primitive is the
 * first in the list or the first after a clip change. `setClip()`, `clipTo()` and `setOpacity()`
 * cost nothing by themselves: a clip change is paid for by the next primitive's command.
 */
struct PrimitiveCost {
    std::uint32_t vertices{0};
    std::uint32_t indices{0};
    std::uint32_t commands{0};

    constexpr bool operator==(const PrimitiveCost&) const = default;
};

/// Sums two costs, for a component whose face is several primitives.
[[nodiscard]] constexpr PrimitiveCost operator+(const PrimitiveCost& a, const PrimitiveCost& b) noexcept {
    return PrimitiveCost{.vertices = a.vertices + b.vertices,
                         .indices = a.indices + b.indices,
                         .commands = a.commands + b.commands};
}

/// Segments one rounded corner is tessellated into. A fixed number, so a corner's cost never
/// depends on its radius: the chord of a 1/32-turn segment departs from the true arc by
/// `r * (1 - cos(pi/32))`, under 0.12 px for a radius up to 24 px.
inline constexpr std::uint32_t cornerSegments = 8;

/// Segments a full turn of an arc or ring is tessellated into; an arc takes the share its sweep
/// covers, rounded up. The chord error is under 0.25 px for a radius up to 200 px.
inline constexpr std::uint32_t arcSegmentsPerTurn = 64;

/// `addRect()`, `addSolidRect()`, `addSolidQuad()` and `addLine()`: two triangles.
inline constexpr PrimitiveCost quadCost{.vertices = 4, .indices = 6, .commands = 1};

/// `addRoundedRect()`: a fan from the centre over four corners of `cornerSegments` each.
inline constexpr PrimitiveCost roundedRectCost{.vertices = 1 + (4 * (cornerSegments + 1)),
                                               .indices = 3 * 4 * (cornerSegments + 1),
                                               .commands = 1};

/// `addBorder()`: a strip between the outer and the inner rounded outline.
inline constexpr PrimitiveCost borderCost{.vertices = 2 * 4 * (cornerSegments + 1),
                                          .indices = 6 * 4 * (cornerSegments + 1),
                                          .commands = 1};

/// `addArc()` at its worst - a sweep just short of a full turn - and `addRing()`, whose closed
/// band shares its first pair of vertices rather than repeating it.
inline constexpr PrimitiveCost arcCost{.vertices = 2 * (arcSegmentsPerTurn + 1),
                                       .indices = 6 * arcSegmentsPerTurn,
                                       .commands = 1};

/**
 * @brief A bounded, non-allocating description of one frame.
 *
 * Construct over caller-owned storage, add primitives, hand the spans to a renderer, `reset()`,
 * repeat. Every `add*` either records the primitive completely or records nothing and returns an
 * error - there is no partial state to unwind.
 *
 * Consecutive primitives sharing a clip rectangle extend the current command rather than starting
 * a new one. That keeps the command count proportional to the number of clip changes rather than
 * to the number of rectangles, which is what makes a command budget a meaningful number.
 */
class DrawList {
public:
    /// Builds a list over `vertices`, `indices` and `commands`, bounded by `budget`.
    ///
    /// The spans must each be at least as large as the budget claims. Passing storage smaller
    /// than the budget is rejected here rather than discovered on the frame that overflows it.
    [[nodiscard]] static mdux::core::Result<DrawList, DrawError> create(
        std::span<UiVertex> vertices, std::span<Index> indices, std::span<DrawCommand> commands,
        const DrawBudget& budget) noexcept;

    /// Records an axis-aligned rectangle in `mode`, sampling `uv` when the mode uses the atlas.
    ///
    /// `uv` is in **normalised** texture coordinates, because the fragment shader samples with
    /// `texture(uAtlas, fragUv)` on a `sampler2D`. See `UvRect` for why this overload exists
    /// alongside the `core::Rect` one.
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addRect(const mdux::core::Rect& rect,
                                                            mdux::core::ColorRgba8 color,
                                                            DrawMode mode,
                                                            const UvRect& uv) noexcept;

    /// Records an axis-aligned rectangle in `mode`, sampling `uv` when the mode uses the atlas.
    ///
    /// Retained for callers whose uv is already whole - a full-sheet quad, or the unit rect. It
    /// converts to `UvRect` unchanged, so it cannot express a fractional coordinate: a glyph's
    /// slot has to go through `mdux.text.draw`, which normalises it against the atlas extent.
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addRect(const mdux::core::Rect& rect,
                                                            mdux::core::ColorRgba8 color,
                                                            DrawMode mode,
                                                            const mdux::core::Rect& uv) noexcept;

    /// Records an untextured rectangle. The common case, and the only one #124 needs.
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addSolidRect(
        const mdux::core::Rect& rect, mdux::core::ColorRgba8 color) noexcept;

    /**
     * @brief Records an untextured quadrilateral from four corners, in order.
     *
     * The primitive `addSolidRect()` cannot express: a stroke segment between two arbitrary points
     * is a rectangle rotated by the segment's slope, and an axis-aligned type has no way to say so.
     * Added for `mdux.medui.trace` (#257) and kept as narrow as that need - `Solid` only, uv zero,
     * because a *textured* rotated quad would additionally have to decide how the atlas maps onto a
     * shape whose edges are not axis-aligned, and nothing asks that question yet.
     *
     * `corners` are joined in the order given and split into two triangles across the 0-2 diagonal,
     * exactly as a rectangle is - so a caller must pass them in ring order (each adjacent to the
     * next), not in a diagonal-first order that would fold the shape into a bowtie.
     *
     * Refused as `DegenerateQuad` when any coordinate is not finite, or when the corners enclose no
     * area. Both are the same defect from a frame's point of view - nothing is drawn - and both are
     * worth refusing rather than recording: a NaN vertex is undefined behaviour in a rasteriser
     * rather than an invisible primitive, and it reaches this call the moment a caller normalises a
     * sample against a zero-width range.
     */
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addSolidQuad(
        const std::array<Point2F, 4>& corners, mdux::core::ColorRgba8 color) noexcept;

    /**
     * @brief Records a straight line of `width` pixels from `from` to `to`, with butt ends.
     *
     * A quad centred on the segment: the ends are square and stop exactly at the two points, so
     * two lines meeting at a point neither overlap there nor leave a gap along their common axis.
     * Refused as `DegenerateShape` when a coordinate or the width is not finite, the width is not
     * positive, or the two points coincide. Costs `quadCost`.
     */
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addLine(Point2F from, Point2F to, float width,
                                                            mdux::core::ColorRgba8 color) noexcept;

    /**
     * @brief Records a filled rectangle whose four corners are quarter circles of `radius` pixels.
     *
     * Each corner is `cornerSegments` chords, and the straight edges between them lie exactly on
     * the rectangle's integer edges - so a rounded rectangle covers the same pixels as `addSolidRect()`
     * everywhere but near its corners. A radius of `min(width, height) / 2` draws a pill, and on a
     * square a disc. A radius of zero is drawn as `addSolidRect()` would draw it.
     *
     * Refused as `DegenerateRect` for a rectangle with no area, and as `DegenerateShape` for a
     * negative radius or one larger than half the shorter side - refused rather than clamped,
     * because a clamped radius is a different shape from the one the caller declared. Costs
     * `roundedRectCost`.
     */
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addRoundedRect(const mdux::core::Rect& rect,
                                                                   mdux::core::Px radius,
                                                                   mdux::core::ColorRgba8 color) noexcept;

    /**
     * @brief Records the outline of a rounded rectangle: a band `thickness` pixels wide, inside `rect`.
     *
     * The stroke is entirely inside `rect`, so a bordered face and its fill share one rectangle and
     * the border never grows the node's bounds. The inner outline's radius is `radius - thickness`,
     * or zero when the band is thicker than the corner - concentric with the outer one, so the band
     * keeps a constant width around each corner. A radius of zero draws a square border.
     *
     * Refused as `DegenerateRect` for a rectangle with no area, and as `DegenerateShape` for a
     * thickness that is not positive or exceeds half the shorter side, or a radius that is negative
     * or exceeds it. Costs `borderCost`.
     */
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addBorder(const mdux::core::Rect& rect,
                                                              mdux::core::Px radius, mdux::core::Px thickness,
                                                              mdux::core::ColorRgba8 color) noexcept;

    /**
     * @brief Records a circular band from `startDegrees` sweeping `sweepDegrees`.
     *
     * Angles are in degrees on the surface: 0 points along +x and positive sweeps turn clockwise as
     * seen on screen, because the surface's y axis points down. The band lies between
     * `outerRadius - thickness` and `outerRadius`; a thickness equal to the radius is a pie slice.
     * The sweep is split into `ceil(|sweep| / 360 * arcSegmentsPerTurn)` equal chords, so the
     * band's ends lie exactly on the requested angles - an arc gauge's value is drawn where the
     * value is, not at the nearest table entry.
     *
     * The sines and cosines come from this module's own polynomial, not from `<cmath>`: a libm's
     * last bit differs between toolchains, and a vertex that moves by one ulp can move an edge
     * pixel. Refused as `DegenerateShape` for a value that is not finite, a radius or thickness
     * that is not positive, a thickness above the radius, a zero sweep, or a sweep beyond a full
     * turn either way. Costs at most `arcCost`.
     */
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addArc(Point2F center, float outerRadius, float thickness,
                                                           float startDegrees, float sweepDegrees,
                                                           mdux::core::ColorRgba8 color) noexcept;

    /// Records a closed ring - `addArc()` over a full turn - or, with `thickness == outerRadius`, a
    /// disc. The band closes on its own first vertices, so no seam is drawn twice. Costs at most
    /// `arcCost`, and is refused on the same terms as `addArc()`.
    [[nodiscard]] mdux::core::ResultVoid<DrawError> addRing(Point2F center, float outerRadius, float thickness,
                                                            mdux::core::ColorRgba8 color) noexcept;

    /// Sets the clip rectangle applied to subsequent primitives. A change starts a new command.
    ///
    /// Replaces whatever clip was in force; `clipTo()` narrows it instead. A default `Rect` means
    /// "no clip".
    void setClip(const mdux::core::Rect& clip) noexcept;

    /**
     * @brief Narrows the clip to its intersection with `clip`, for nested content.
     *
     * With no clip in force it sets `clip`; otherwise the new clip is the overlap of the two, so a
     * child can never draw outside a parent that clipped it. Refused as `EmptyClip`, with the clip
     * in force unchanged, when `clip` has no area, starts left of or above the surface's origin (a
     * scissor offset cannot be negative), ends beyond `INT32_MAX` (nor can a scissor's far edge), or
     * does not overlap the clip in force.
     *
     * The refusal is the point of returning a result: an empty intersection cannot be recorded as a
     * clip, because the empty `Rect` already means "no clip" - recording it would draw the content
     * everywhere instead of nowhere. A caller that is refused has content that is wholly clipped
     * away, and skips drawing it. `clip()` before the call and `setClip()` after restore the parent.
     */
    [[nodiscard]] mdux::core::ResultVoid<DrawError> clipTo(const mdux::core::Rect& clip) noexcept;

    /// The clip in force; a default `Rect` when there is none.
    [[nodiscard]] const mdux::core::Rect& clip() const noexcept { return clip_; }

    /**
     * @brief Sets the constant opacity applied to subsequent primitives, 255 being opaque.
     *
     * Every primitive recorded afterwards has its colour's alpha scaled by `applyOpacity()`, on the
     * CPU and in integers, so the shader is unchanged and the byte in the vertex is the byte a test
     * can predict. It is per primitive, not per group: two overlapping translucent primitives blend
     * with each other, as they would at that alpha anyway. Costs nothing. `reset()` restores 255.
     */
    void setOpacity(std::uint8_t opacity) noexcept { opacity_ = opacity; }

    /// The opacity in force, 255 when none was set.
    [[nodiscard]] std::uint8_t opacity() const noexcept { return opacity_; }

    /// Empties the list without touching the storage or the budget.
    void reset() noexcept;

    /**
     * @brief A position in the list, for undoing a composite record that fails partway.
     *
     * Opaque, and only its own list can read it. The counters were public in the first version of
     * this, which meant a caller could assemble one by hand or hand back a marker from a different
     * list - and `rollback()` writes through `commandCount`, so a marker claiming more commands
     * than the storage holds is an out-of-bounds write rather than a wrong picture. Carrying the
     * owning list and keeping the fields private makes both mistakes unspellable.
     *
     * Copyable and cheap. The owner is compared, never dereferenced, so a marker outliving its
     * list is a mismatch rather than a dangling read.
     */
    class Marker {
    public:
        Marker() noexcept = default;

    private:
        friend class DrawList;

        const DrawList* owner{nullptr};
        std::uint32_t vertexCount{0};
        std::uint32_t indexCount{0};
        std::uint32_t commandCount{0};
        std::uint32_t lastCommandIndexCount{0};
        mdux::core::Rect clip{};
        std::uint8_t opacity{255};
    };

    /// The list's current position, for a later `rollback()`.
    [[nodiscard]] Marker mark() const noexcept;

    /**
     * @brief Discards everything recorded since `marker`, restoring the clip and opacity in force.
     *
     * For the caller that records several primitives as one unit and must not leave half of it in
     * the frame - a glyph run whose fourth record names a glyph the package does not have should
     * draw no glyphs, not three. `reset()` cannot do this: it empties the whole list, including
     * whatever was recorded before the unit began.
     *
     * Restoring `commandCount` alone is not enough, which is why the marker carries a fourth
     * number: `addRect()` extends the last command's `indexCount` when the clip has not changed
     * rather than starting a new command, so a rolled-back list would otherwise keep a command
     * claiming indices that are no longer there.
     *
     * A marker from another list, or a default-constructed one, is refused - it names a position
     * in something else. So is one whose counters exceed this list's, which can only mean the list
     * was already rolled back past it. Both return `WrongList`; neither can move a counter forward
     * or write outside the storage, which is the property that matters, since `rollback()` writes
     * through the command count.
     */
    [[nodiscard]] mdux::core::ResultVoid<DrawError> rollback(const Marker& marker) noexcept;

    [[nodiscard]] std::span<const UiVertex> vertices() const noexcept {
        return vertices_.subspan(0, vertexCount_);
    }
    [[nodiscard]] std::span<const Index> indices() const noexcept {
        return indices_.subspan(0, indexCount_);
    }
    [[nodiscard]] std::span<const DrawCommand> commands() const noexcept {
        return commands_.subspan(0, commandCount_);
    }
    [[nodiscard]] const DrawBudget& budget() const noexcept { return budget_; }
    [[nodiscard]] bool empty() const noexcept { return indexCount_ == 0; }

private:
    DrawList() noexcept = default;

    /// Appends four already-computed vertices as two triangles, or refuses on a budget.
    ///
    /// Everything `addRect()` and `addSolidQuad()` do once their own geometry is settled: the three
    /// budget checks, the fixed 0-1-2 / 0-2-3 split, and extending the current command or starting a
    /// new one. Shared rather than written twice because the property that matters here is "past the
    /// checks nothing can fail, so the list never holds a half-recorded primitive" - and a second
    /// copy of it would be a second place for that to stop being true.
    [[nodiscard]] mdux::core::ResultVoid<DrawError> appendQuad(const std::array<UiVertex, 4>& corners) noexcept;

    /// The general form of `appendQuad()`: `vertices` and triangles indexing into them from zero.
    ///
    /// The same all-or-nothing contract - every budget is checked before anything is written - for
    /// the tessellated primitives, whose vertex and index counts are fixed by their kind but are not
    /// four and six. `indices` are relative to `vertices` and are rebased onto the list here.
    [[nodiscard]] mdux::core::ResultVoid<DrawError> appendMesh(std::span<const UiVertex> vertices,
                                                               std::span<const Index> indices) noexcept;

    /**
     * @brief Storage past the counters for one mesh, already checked against every budget.
     *
     * The tessellated primitives write their vertices and their mesh-relative indices straight into
     * the list's own storage rather than into a scratch array on the stack - a 130-vertex arc's
     * scratch alone is past the 4 KiB frame some toolchains enforce. Writing past the counters is
     * invisible until `commitMesh()` moves them: `vertices()`, `indices()` and `commands()` all end
     * at the counters, which is the property `rollback()` already relies on. So a primitive that is
     * refused after it was written leaves nothing behind but bytes no observer can read.
     */
    struct MeshSlot {
        std::span<UiVertex> vertices;
        std::span<Index> indices;
        bool newCommand{false};
    };

    /// The slot for a mesh of `vertexCount` vertices and `indexCount` indices, or the budget it exceeds.
    [[nodiscard]] mdux::core::Result<MeshSlot, DrawError> reserveMesh(std::uint32_t vertexCount,
                                                                      std::uint32_t indexCount) noexcept;

    /// Rebases the slot's mesh-relative indices onto the list and moves the counters past it.
    void commitMesh(const MeshSlot& slot) noexcept;

    std::span<UiVertex> vertices_;
    std::span<Index> indices_;
    std::span<DrawCommand> commands_;
    DrawBudget budget_{};
    std::uint32_t vertexCount_{0};
    std::uint32_t indexCount_{0};
    std::uint32_t commandCount_{0};
    /// The clip every subsequent primitive is recorded under. A default-constructed Rect means
    /// "no clip", which is also what `reset()` restores - so no separate "is one set?" flag is
    /// needed, and one did exist here without ever being read.
    mdux::core::Rect clip_{};
    /// The opacity every subsequent primitive's alpha is scaled by. 255 leaves it unchanged.
    std::uint8_t opacity_{255};
};

}  // namespace mdux::draw
