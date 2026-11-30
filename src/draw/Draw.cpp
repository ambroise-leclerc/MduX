// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-02
//
// MduX — mdux.draw
// Role: Implementation of the governed fixed-budget draw types.
// Zone: governed | Alloc: none | Throws: never
// Compliance: ADR-004 Trust zones in C++
// Compliance: ADR-005 Error handling and exceptions policy
// LLM: Read ADR-029 and tests/draw/PrimitiveTests.cpp. Budget checks are written as remaining-capacity subtractions;
//      rewriting one as an addition reopens overflow near the limit.
//
// Nothing here allocates, throws, or recurses. Every budget check is written as a subtraction
// against the remaining capacity rather than an addition compared to the limit, so a count near
// the top of its range cannot overflow into looking acceptable.

module;

module mdux.draw;

import std;
import mdux.core.result;
import mdux.core.units;

namespace mdux::draw {

using mdux::core::err;
using mdux::core::Result;
using mdux::core::ResultVoid;

namespace {

/// Vertices and indices one rectangle costs. Two triangles sharing a diagonal.
constexpr std::uint32_t verticesPerRect = quadCost.vertices;
constexpr std::uint32_t indicesPerRect = quadCost.indices;

/// The two triangles of a quad, over its corners in ring order: the fixed 0-1-2 / 0-2-3 split.
constexpr std::array<Index, indicesPerRect> quadIndices{0, 1, 2, 0, 2, 3};

/// Points on one rounded outline: four corners of `cornerSegments + 1` points each.
constexpr std::uint32_t outlinePoints = 4 * (cornerSegments + 1);

static_assert(roundedRectCost.vertices == outlinePoints + 1, "a fan is its outline plus a centre");
static_assert(roundedRectCost.indices == 3 * outlinePoints, "a fan has one triangle per outline edge");
static_assert(borderCost.vertices == 2 * outlinePoints, "a border pairs an outer and an inner outline");
static_assert(borderCost.indices == 6 * outlinePoints, "a border has one quad per outline edge");

/// A cosine and a sine, in double precision.
struct UnitVector {
    double c{1.0};
    double s{0.0};
};

/**
 * @brief cos and sin of an angle in degrees, computed the same way on every toolchain.
 *
 * Not `std::sin`/`std::cos`. The standard does not require a libm to round them correctly, and
 * glibc, the MSVC CRT and Apple's libm disagree in the last bit for some arguments - which, once a
 * vertex lands within a rounding error of a pixel centre, is a pixel that differs between CI legs.
 * Everything here is an IEEE operation the language does fix: `fmod` is exact by definition, the
 * reduction to a quadrant subtracts an exact multiple of 90, and the two polynomials are Taylor
 * series evaluated in a fixed order. MduXCore is built with FP contraction off
 * (`mdux_enforce_fp_determinism`), so no compiler may fuse a step into an FMA that rounds once.
 *
 * Truncated after the 1/17! and 1/16! terms: on |r| <= pi/4 the first omitted term is below 5e-17,
 * smaller than a double's own spacing near one - far below the float the vertex stores. The
 * cardinal angles come out exact (sin 0 is 0, cos 0 is 1), which is what keeps a rounded
 * rectangle's straight edges on its integer rectangle.
 */
[[nodiscard]] UnitVector unitVector(double degrees) noexcept {
    double reduced = std::fmod(degrees, 360.0);
    if (reduced < 0.0) {
        reduced += 360.0;
    }
    const double quadrant = std::floor((reduced / 90.0) + 0.5);
    const double offset = reduced - (quadrant * 90.0);
    constexpr double radiansPerDegree = 3.14159265358979323846 / 180.0;
    const double r = offset * radiansPerDegree;
    const double r2 = r * r;

    const double sine =
        r * (1.0 +
             r2 * (-1.0 / 6.0 +
                   r2 * (1.0 / 120.0 +
                         r2 * (-1.0 / 5040.0 +
                               r2 * (1.0 / 362880.0 +
                                     r2 * (-1.0 / 39916800.0 +
                                           r2 * (1.0 / 6227020800.0 + r2 * (-1.0 / 1307674368000.0 +
                                                                             r2 / 355687428096000.0))))))));
    const double cosine =
        1.0 +
        r2 * (-1.0 / 2.0 +
              r2 * (1.0 / 24.0 +
                    r2 * (-1.0 / 720.0 +
                          r2 * (1.0 / 40320.0 +
                                r2 * (-1.0 / 3628800.0 +
                                      r2 * (1.0 / 479001600.0 +
                                            r2 * (-1.0 / 87178291200.0 + r2 / 20922789888000.0)))))));

    // angle = 90 * quadrant + offset, so each quadrant is a rotation of the first.
    switch (static_cast<int>(quadrant) % 4) {
    case 1:
        return UnitVector{.c = -sine, .s = cosine};
    case 2:
        return UnitVector{.c = -cosine, .s = -sine};
    case 3:
        return UnitVector{.c = sine, .s = -cosine};
    default:
        return UnitVector{.c = cosine, .s = sine};
    }
}

[[nodiscard]] UiVertex solidVertex(double x, double y, std::uint32_t packed) noexcept {
    return UiVertex{.x = static_cast<float>(x),
                    .y = static_cast<float>(y),
                    .u = 0.0F,
                    .v = 0.0F,
                    .color = packed,
                    .mode = static_cast<std::uint32_t>(DrawMode::Solid)};
}

/// Whether `value` converts to a finite float. Checked before the conversion rather than after it,
/// because converting a double outside float's range is undefined behaviour, not infinity.
[[nodiscard]] bool fitsFloat(double value) noexcept {
    return std::fabs(value) <= static_cast<double>(std::numeric_limits<float>::max());
}

/**
 * @brief Whether a tessellated mesh still covers any area once its vertices are floats.
 *
 * A primitive's parameters can describe an area that its float vertices no longer do: a 1 px line
 * at y = 1e8, where float's spacing is 8, has two distinct edges in double and one in float. The
 * parameter checks cannot see that - it is a property of the conversion - so it is measured on the
 * converted vertices, as the sum of every triangle's doubled area, and a mesh whose sum is zero is
 * refused instead of being recorded as a primitive that draws nothing.
 *
 * Relative to the first vertex and accumulated in double, for `addSolidQuad()`'s reason: over
 * absolute coordinates the products cancel and a small area far from the origin reads as none.
 */
[[nodiscard]] bool coversArea(std::span<const UiVertex> vertices, std::span<const Index> indices) noexcept {
    const double originX = static_cast<double>(vertices[0].x);
    const double originY = static_cast<double>(vertices[0].y);
    double doubledArea = 0.0;
    for (std::size_t t = 0; t + 2 < indices.size(); t += 3) {
        const UiVertex& a = vertices[indices[t]];
        const UiVertex& b = vertices[indices[t + 1]];
        const UiVertex& c = vertices[indices[t + 2]];
        const double ax = static_cast<double>(a.x) - originX;
        const double ay = static_cast<double>(a.y) - originY;
        const double bx = static_cast<double>(b.x) - originX;
        const double by = static_cast<double>(b.y) - originY;
        const double cx = static_cast<double>(c.x) - originX;
        const double cy = static_cast<double>(c.y) - originY;
        doubledArea += std::fabs(((bx - ax) * (cy - ay)) - ((cx - ax) * (by - ay)));
    }
    return doubledArea > 0.0;
}

/**
 * @brief Writes the outline of a rounded rectangle into `out`, clockwise from the top-left corner.
 *
 * Each corner is `cornerSegments + 1` points on a quarter circle, first point and last included,
 * so consecutive corners are joined by the straight edge between them. The corner centres sit
 * `radius` in from each edge; at the cardinal angles `unitVector()` is exact, so the points that
 * begin and end each straight edge lie on the rectangle's own integer edges. A radius of zero
 * collapses each corner to its rectangle corner, repeated - harmless, since the triangles it
 * produces have no area.
 */
void roundedOutline(double left, double top, double right, double bottom, double radius,
                    std::uint32_t packed, std::span<UiVertex, outlinePoints> out) noexcept {
    struct Corner {
        double cx;
        double cy;
        double startDegrees;
    };
    // Clockwise on screen, where y points down: top-left sweeps from 180 to 270 degrees.
    const std::array<Corner, 4> corners{Corner{.cx = left + radius, .cy = top + radius, .startDegrees = 180.0},
                                        Corner{.cx = right - radius, .cy = top + radius, .startDegrees = 270.0},
                                        Corner{.cx = right - radius, .cy = bottom - radius, .startDegrees = 0.0},
                                        Corner{.cx = left + radius, .cy = bottom - radius, .startDegrees = 90.0}};
    constexpr double stepDegrees = 90.0 / static_cast<double>(cornerSegments);
    std::size_t next = 0;
    for (const Corner& corner : corners) {
        for (std::uint32_t k = 0; k <= cornerSegments; ++k) {
            const UnitVector direction = unitVector(corner.startDegrees + (stepDegrees * static_cast<double>(k)));
            out[next++] = solidVertex(corner.cx + (radius * direction.c), corner.cy + (radius * direction.s), packed);
        }
    }
}

[[nodiscard]] bool validRect(const mdux::core::Rect& rect) noexcept {
    return rect.width > 0 && rect.height > 0;
}

/// Whether a clip rectangle means "no clip", by the renderer's rule: a zero-sized one.
[[nodiscard]] bool noClip(const mdux::core::Rect& clip) noexcept {
    return clip.width <= 0 || clip.height <= 0;
}

}  // namespace

std::string_view describe(DrawError error) noexcept {
    switch (error) {
    case DrawError::EmptyBudget:
        return "budget has no room for a primitive";
    case DrawError::BudgetExceedsIndexWidth:
        return "budget exceeds what a 16-bit index can address";
    case DrawError::StorageTooSmall:
        return "supplied storage is smaller than the budget claims";
    case DrawError::VertexBudgetExceeded:
        return "vertex budget exceeded";
    case DrawError::IndexBudgetExceeded:
        return "index budget exceeded";
    case DrawError::CommandBudgetExceeded:
        return "command budget exceeded";
    case DrawError::DegenerateRect:
        return "rectangle has zero or negative width or height";
    case DrawError::WrongList:
        return "a rollback marker names a position in a different list, or in none";
    case DrawError::DegenerateQuad:
        return "a quad's corners enclose no area, or one of them is not finite";
    case DrawError::DegenerateShape:
        return "a line, rounded rectangle, border, arc or ring describes no area, in its parameters or its float vertices";
    case DrawError::EmptyClip:
        return "a clip leaves nothing visible";
    }
    return "unknown draw error";
}

Result<DrawList, DrawError> DrawList::create(std::span<UiVertex> vertices, std::span<Index> indices,
                                             std::span<DrawCommand> commands,
                                             const DrawBudget& budget) noexcept {
    if (budget.maxVertices < verticesPerRect || budget.maxIndices < indicesPerRect ||
        budget.maxCommands == 0) {
        return err(DrawError::EmptyBudget);
    }
    if (budget.maxVertices > maxIndexableVertices) {
        return err(DrawError::BudgetExceedsIndexWidth);
    }
    if (vertices.size() < budget.maxVertices || indices.size() < budget.maxIndices ||
        commands.size() < budget.maxCommands) {
        return err(DrawError::StorageTooSmall);
    }

    DrawList list;
    list.vertices_ = vertices;
    list.indices_ = indices;
    list.commands_ = commands;
    list.budget_ = budget;
    return list;
}

void DrawList::reset() noexcept {
    vertexCount_ = 0;
    indexCount_ = 0;
    commandCount_ = 0;
    clip_ = {};
    opacity_ = 255;
}

DrawList::Marker DrawList::mark() const noexcept {
    Marker marker;
    marker.owner = this;
    marker.vertexCount = vertexCount_;
    marker.indexCount = indexCount_;
    marker.commandCount = commandCount_;
    // The last command's index count, because addRect() extends it in place when the clip has not
    // changed. Restoring commandCount_ alone would leave that command claiming indices the
    // rollback took away.
    marker.lastCommandIndexCount = commandCount_ == 0 ? 0U : commands_[commandCount_ - 1].indexCount;
    marker.clip = clip_;
    marker.opacity = opacity_;
    return marker;
}

ResultVoid<DrawError> DrawList::rollback(const Marker& marker) noexcept {
    // Compared, never dereferenced: a marker that outlived its list is a mismatch here rather than
    // a read through a dangling pointer.
    if (marker.owner != this) {
        return err(DrawError::WrongList);
    }
    // Backwards only. Every counter this restores indexes storage the list validated at create(),
    // so a marker naming a larger position could put commandCount_ past the span and make the
    // write below out of bounds. Refusing is cheap; the alternative is trusting a number that came
    // from outside this call.
    if (marker.vertexCount > vertexCount_ || marker.indexCount > indexCount_ ||
        marker.commandCount > commandCount_) {
        return err(DrawError::WrongList);
    }

    vertexCount_ = marker.vertexCount;
    indexCount_ = marker.indexCount;
    commandCount_ = marker.commandCount;
    if (commandCount_ > 0) {
        commands_[commandCount_ - 1].indexCount = marker.lastCommandIndexCount;
    }
    clip_ = marker.clip;
    opacity_ = marker.opacity;
    // The storage is not cleared. Nothing reads past the counters - vertices(), indices() and
    // commands() all subspan by them - so zeroing would be work no observer can tell apart from
    // not doing it, on the failure path of a frame that is about to be discarded anyway.
    return {};
}

void DrawList::setClip(const mdux::core::Rect& clip) noexcept {
    // Recorded rather than applied: the next primitive notices the change and starts a command.
    // Doing it here would emit an empty command for a clip nothing was drawn under.
    clip_ = clip;
}

ResultVoid<DrawError> DrawList::addSolidRect(const mdux::core::Rect& rect,
                                             mdux::core::ColorRgba8 color) noexcept {
    // A solid primitive still carries uv, because the vertex layout is fixed and the fragment
    // shader ignores it in this mode. Zero rather than left undefined: an uninitialised float in
    // a buffer that is hashed or compared would make a frame non-reproducible.
    return addRect(rect, color, DrawMode::Solid, mdux::core::Rect{});
}

ResultVoid<DrawError> DrawList::addSolidQuad(const std::array<Point2F, 4>& corners,
                                             mdux::core::ColorRgba8 color) noexcept {
    // Finiteness first, because every test below it is a comparison and a NaN compares false
    // against all of them - so an unchecked NaN would fall through the area test as "not
    // degenerate" and reach the rasteriser, where it is undefined behaviour rather than an
    // invisible primitive. Same reasoning as `medui::quantise()`'s NaN clause, different remedy:
    // there the value has a defensible zero, here it does not.
    for (const Point2F& corner : corners) {
        if (!std::isfinite(corner.x) || !std::isfinite(corner.y)) {
            return err(DrawError::DegenerateQuad);
        }
    }

    // Twice the signed area, by the shoelace formula over the ring. Zero means the four corners are
    // collinear or coincident, which is `addRect()`'s DegenerateRect in the shape a quad has it.
    // The sign is not checked: a caller may wind either way, and the fixed 0-1-2 / 0-2-3 split
    // draws both - the pipeline disables face culling, so winding is not a visibility question.
    //
    // Measured relative to the first corner, and accumulated in double. Both matter, and neither is
    // caution for its own sake: over absolute coordinates the two products are of similar magnitude
    // and their difference is the area, so a small quad far from the origin loses that difference to
    // rounding. A 1px cap at (4096, 4096) cancels to exactly zero in float and reads as collinear -
    // which is a trace refusing to draw because of where it was placed. Translating first is exact
    // (a float minus a float is exact in double) and makes the products small; the double
    // accumulation then keeps a unit area from vanishing under coordinates a surface can reach.
    // Translation does not change an area, so this is the same test, computed where it survives.
    const double originX     = static_cast<double>(corners[0].x);
    const double originY     = static_cast<double>(corners[0].y);
    double       doubledArea = 0.0;
    for (std::size_t i = 0; i < corners.size(); ++i) {
        const Point2F& a  = corners[i];
        const Point2F& b  = corners[(i + 1) % corners.size()];
        const double   ax = static_cast<double>(a.x) - originX;
        const double   ay = static_cast<double>(a.y) - originY;
        const double   bx = static_cast<double>(b.x) - originX;
        const double   by = static_cast<double>(b.y) - originY;
        doubledArea += (ax * by) - (bx * ay);
    }
    if (!(doubledArea > 0.0) && !(doubledArea < 0.0)) {
        return err(DrawError::DegenerateQuad);
    }

    const std::uint32_t packed = packColor(applyOpacity(color, opacity_));
    const auto modeValue = static_cast<std::uint32_t>(DrawMode::Solid);
    std::array<UiVertex, 4> vertices{};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        // uv is zero rather than left alone, for addSolidRect()'s reason: the vertex layout is
        // fixed and an uninitialised float in a buffer that is compared makes a frame irreproducible.
        vertices[i] = UiVertex{.x = corners[i].x,
                               .y = corners[i].y,
                               .u = 0.0F,
                               .v = 0.0F,
                               .color = packed,
                               .mode = modeValue};
    }
    return appendQuad(vertices);
}

ResultVoid<DrawError> DrawList::addRect(const mdux::core::Rect& rect, mdux::core::ColorRgba8 color,
                                        DrawMode mode, const mdux::core::Rect& uv) noexcept {
    // Widening only - the integer overload cannot express a fractional coordinate, which is
    // exactly why glyphs go through mdux.text.draw instead.
    return addRect(rect, color, mode,
                   UvRect{.u0 = static_cast<float>(uv.x),
                          .v0 = static_cast<float>(uv.y),
                          .u1 = static_cast<float>(uv.right()),
                          .v1 = static_cast<float>(uv.bottom())});
}

ResultVoid<DrawError> DrawList::addRect(const mdux::core::Rect& rect, mdux::core::ColorRgba8 color,
                                        DrawMode mode, const UvRect& uv) noexcept {
    if (rect.width <= 0 || rect.height <= 0) {
        return err(DrawError::DegenerateRect);
    }

    const auto left = static_cast<float>(rect.x);
    const auto top = static_cast<float>(rect.y);
    const auto right = static_cast<float>(rect.right());
    const auto bottom = static_cast<float>(rect.bottom());
    const auto u0 = uv.u0;
    const auto v0 = uv.v0;
    const auto u1 = uv.u1;
    const auto v1 = uv.v1;
    const std::uint32_t packed = packColor(applyOpacity(color, opacity_));
    const auto modeValue = static_cast<std::uint32_t>(mode);

    // Corner order is fixed: top-left, top-right, bottom-right, bottom-left. Two frames built
    // from the same primitives must produce byte-identical buffers, which a varying order would
    // break for no benefit.
    return appendQuad(std::array<UiVertex, 4>{
        UiVertex{.x = left, .y = top, .u = u0, .v = v0, .color = packed, .mode = modeValue},
        UiVertex{.x = right, .y = top, .u = u1, .v = v0, .color = packed, .mode = modeValue},
        UiVertex{.x = right, .y = bottom, .u = u1, .v = v1, .color = packed, .mode = modeValue},
        UiVertex{.x = left, .y = bottom, .u = u0, .v = v1, .color = packed, .mode = modeValue}});
}

ResultVoid<DrawError> DrawList::addLine(Point2F from, Point2F to, float width,
                                        mdux::core::ColorRgba8 color) noexcept {
    if (!std::isfinite(from.x) || !std::isfinite(from.y) || !std::isfinite(to.x) || !std::isfinite(to.y) ||
        !std::isfinite(width) || !(width > 0.0F)) {
        return err(DrawError::DegenerateShape);
    }
    // In double, for addSolidQuad()'s reason: the normal of a short segment far from the origin
    // would otherwise lose its direction to cancellation.
    const double dx = static_cast<double>(to.x) - static_cast<double>(from.x);
    const double dy = static_cast<double>(to.y) - static_cast<double>(from.y);
    const double length = std::sqrt((dx * dx) + (dy * dy));
    if (!(length > 0.0)) {
        return err(DrawError::DegenerateShape);
    }
    // The unit normal scaled to half the width. sqrt and division are correctly rounded IEEE
    // operations, so an axis-aligned line's corners land exactly on the half-width offsets.
    const double half = static_cast<double>(width) / 2.0;
    const double nx = (-dy / length) * half;
    const double ny = (dx / length) * half;

    const double fromX = static_cast<double>(from.x);
    const double fromY = static_cast<double>(from.y);
    const double toX = static_cast<double>(to.x);
    const double toY = static_cast<double>(to.y);
    const std::array<std::array<double, 2>, 4> corners{std::array{fromX + nx, fromY + ny},
                                                       std::array{toX + nx, toY + ny},
                                                       std::array{toX - nx, toY - ny},
                                                       std::array{fromX - nx, fromY - ny}};
    for (const auto& corner : corners) {
        if (!fitsFloat(corner[0]) || !fitsFloat(corner[1])) {
            return err(DrawError::DegenerateShape);
        }
    }
    const std::uint32_t packed = packColor(applyOpacity(color, opacity_));
    std::array<UiVertex, 4> vertices{};
    for (std::size_t i = 0; i < corners.size(); ++i) {
        vertices[i] = solidVertex(corners[i][0], corners[i][1], packed);
    }
    if (!coversArea(vertices, quadIndices)) {
        return err(DrawError::DegenerateShape);
    }
    return appendQuad(vertices);
}

ResultVoid<DrawError> DrawList::addRoundedRect(const mdux::core::Rect& rect, mdux::core::Px radius,
                                               mdux::core::ColorRgba8 color) noexcept {
    if (!validRect(rect)) {
        return err(DrawError::DegenerateRect);
    }
    // Compared as 2r against the side in 64 bits, so neither a halving that rounds down nor a
    // doubling that overflows can admit a radius the rectangle cannot hold.
    if (radius < 0 || 2 * static_cast<std::int64_t>(radius) > std::min(rect.width, rect.height)) {
        return err(DrawError::DegenerateShape);
    }
    const double left = rect.x;
    const double top = rect.y;
    const double right = static_cast<double>(rect.x) + rect.width;
    const double bottom = static_cast<double>(rect.y) + rect.height;
    const std::uint32_t packed = packColor(applyOpacity(color, opacity_));

    if (radius == 0) {
        // A fan of zero-length corners would draw the same pixels at nine times the cost, so this is
        // the quad addSolidRect() records - built here rather than delegated, because its edges are
        // widened to double before they are added (a rectangle ending past INT32_MAX cannot overflow)
        // and its float vertices are checked for area like every other primitive's.
        const std::array<UiVertex, 4> corners{solidVertex(left, top, packed), solidVertex(right, top, packed),
                                              solidVertex(right, bottom, packed), solidVertex(left, bottom, packed)};
        if (!coversArea(corners, quadIndices)) {
            return err(DrawError::DegenerateShape);
        }
        return appendQuad(corners);
    }

    // A fan from the centre: the outline is convex, so every triangle lies inside it and no two
    // overlap - which matters under a translucent colour, where an overlap would blend twice.
    auto slot = reserveMesh(roundedRectCost.vertices, roundedRectCost.indices);
    if (!slot.has_value()) {
        return err(slot.error());
    }
    slot->vertices[0] = solidVertex((left + right) / 2.0, (top + bottom) / 2.0, packed);
    roundedOutline(left, top, right, bottom, radius, packed,
                   std::span<UiVertex, outlinePoints>{slot->vertices.data() + 1, outlinePoints});
    for (std::uint32_t i = 0; i < outlinePoints; ++i) {
        slot->indices[(3 * i) + 0] = 0;
        slot->indices[(3 * i) + 1] = static_cast<Index>(1 + i);
        slot->indices[(3 * i) + 2] = static_cast<Index>(1 + ((i + 1) % outlinePoints));
    }
    if (!coversArea(slot->vertices, slot->indices)) {
        return err(DrawError::DegenerateShape);
    }
    commitMesh(*slot);
    return {};
}

ResultVoid<DrawError> DrawList::addBorder(const mdux::core::Rect& rect, mdux::core::Px radius,
                                          mdux::core::Px thickness, mdux::core::ColorRgba8 color) noexcept {
    if (!validRect(rect)) {
        return err(DrawError::DegenerateRect);
    }
    const std::int64_t shorter = std::min(rect.width, rect.height);
    if (thickness <= 0 || 2 * static_cast<std::int64_t>(thickness) > shorter || radius < 0 ||
        2 * static_cast<std::int64_t>(radius) > shorter) {
        return err(DrawError::DegenerateShape);
    }

    const double left = rect.x;
    const double top = rect.y;
    const double right = static_cast<double>(rect.x) + rect.width;
    const double bottom = static_cast<double>(rect.y) + rect.height;
    const double inset = thickness;
    // Concentric with the outer corner while the band is thinner than it, and a sharp inner corner
    // once it is not: either way the band is `thickness` wide along every straight edge.
    const double innerRadius = radius > thickness ? static_cast<double>(radius - thickness) : 0.0;
    const std::uint32_t packed = packColor(applyOpacity(color, opacity_));

    auto slot = reserveMesh(borderCost.vertices, borderCost.indices);
    if (!slot.has_value()) {
        return err(slot.error());
    }
    roundedOutline(left, top, right, bottom, radius, packed,
                   std::span<UiVertex, outlinePoints>{slot->vertices.data(), outlinePoints});
    roundedOutline(left + inset, top + inset, right - inset, bottom - inset, innerRadius, packed,
                   std::span<UiVertex, outlinePoints>{slot->vertices.data() + outlinePoints, outlinePoints});

    // One quad per outline edge, between outer points i, i+1 and the inner points at the same
    // angles. Both outlines are parametrised identically, so the quads tile the band edge to edge.
    for (std::uint32_t i = 0; i < outlinePoints; ++i) {
        const std::uint32_t j = (i + 1) % outlinePoints;
        const auto outerI = static_cast<Index>(i);
        const auto outerJ = static_cast<Index>(j);
        const auto innerI = static_cast<Index>(outlinePoints + i);
        const auto innerJ = static_cast<Index>(outlinePoints + j);
        const std::array<Index, 6> quad{outerI, outerJ, innerJ, outerI, innerJ, innerI};
        for (std::size_t k = 0; k < quad.size(); ++k) {
            slot->indices[(6 * i) + k] = quad[k];
        }
    }
    if (!coversArea(slot->vertices, slot->indices)) {
        return err(DrawError::DegenerateShape);
    }
    commitMesh(*slot);
    return {};
}

ResultVoid<DrawError> DrawList::addArc(Point2F center, float outerRadius, float thickness, float startDegrees,
                                       float sweepDegrees, mdux::core::ColorRgba8 color) noexcept {
    if (!std::isfinite(center.x) || !std::isfinite(center.y) || !std::isfinite(outerRadius) ||
        !std::isfinite(thickness) || !std::isfinite(startDegrees) || !std::isfinite(sweepDegrees)) {
        return err(DrawError::DegenerateShape);
    }
    const double sweepMagnitude = std::fabs(static_cast<double>(sweepDegrees));
    if (!(outerRadius > 0.0F) || !(thickness > 0.0F) || thickness > outerRadius || !(sweepMagnitude > 0.0) ||
        sweepMagnitude > 360.0) {
        return err(DrawError::DegenerateShape);
    }

    // A full turn closes on its own first pair of vertices instead of computing a last pair at
    // start + 360: the two would be the same point only up to rounding, and a seam whose two sides
    // do not share bit-identical vertices can leave a pixel uncovered or cover one twice.
    const bool closed = sweepMagnitude == 360.0;
    const auto segments = static_cast<std::uint32_t>(
        std::clamp(std::ceil(sweepMagnitude * static_cast<double>(arcSegmentsPerTurn) / 360.0), 1.0,
                   static_cast<double>(arcSegmentsPerTurn)));
    const std::uint32_t pairs = closed ? segments : segments + 1;

    const double cx = static_cast<double>(center.x);
    const double cy = static_cast<double>(center.y);
    const double outer = static_cast<double>(outerRadius);
    const double inner = static_cast<double>(outerRadius) - static_cast<double>(thickness);
    // Reduced before the per-segment offsets are added, not after: at a start of 1e20 a double's
    // spacing is far above 360, so `start + offset` would be `start` for every segment and the band
    // would collapse onto one angle. fmod is exact, so a start already within a turn is unchanged.
    const double start = std::fmod(static_cast<double>(startDegrees), 360.0);
    const double sweep = static_cast<double>(sweepDegrees);
    const std::uint32_t packed = packColor(applyOpacity(color, opacity_));

    auto slot = reserveMesh(2 * pairs, 6 * segments);
    if (!slot.has_value()) {
        return err(slot.error());
    }
    for (std::uint32_t i = 0; i < pairs; ++i) {
        // The last pair of an open arc is computed at exactly start + sweep, so the band ends where
        // it was asked to rather than at the nearest chord.
        const double degrees = start + ((sweep * static_cast<double>(i)) / static_cast<double>(segments));
        const UnitVector direction = unitVector(degrees);
        const double outerX = cx + (outer * direction.c);
        const double outerY = cy + (outer * direction.s);
        const double innerX = cx + (inner * direction.c);
        const double innerY = cy + (inner * direction.s);
        if (!fitsFloat(outerX) || !fitsFloat(outerY) || !fitsFloat(innerX) || !fitsFloat(innerY)) {
            return err(DrawError::DegenerateShape);
        }
        slot->vertices[2 * i] = solidVertex(outerX, outerY, packed);
        slot->vertices[(2 * i) + 1] = solidVertex(innerX, innerY, packed);
    }

    for (std::uint32_t i = 0; i < segments; ++i) {
        const std::uint32_t j = (i + 1) % pairs;
        const auto outerI = static_cast<Index>(2 * i);
        const auto innerI = static_cast<Index>((2 * i) + 1);
        const auto outerJ = static_cast<Index>(2 * j);
        const auto innerJ = static_cast<Index>((2 * j) + 1);
        const std::array<Index, 6> quad{outerI, outerJ, innerJ, outerI, innerJ, innerI};
        for (std::size_t k = 0; k < quad.size(); ++k) {
            slot->indices[(6 * i) + k] = quad[k];
        }
    }
    if (!coversArea(slot->vertices, slot->indices)) {
        return err(DrawError::DegenerateShape);
    }
    commitMesh(*slot);
    return {};
}

ResultVoid<DrawError> DrawList::addRing(Point2F center, float outerRadius, float thickness,
                                        mdux::core::ColorRgba8 color) noexcept {
    return addArc(center, outerRadius, thickness, 0.0F, 360.0F, color);
}

ResultVoid<DrawError> DrawList::clipTo(const mdux::core::Rect& clip) noexcept {
    if (clip.width <= 0 || clip.height <= 0 || clip.x < 0 || clip.y < 0) {
        return err(DrawError::EmptyClip);
    }
    // A scissor's offset plus its extent must not exceed INT32_MAX, so a clip whose far edge does
    // would be accepted here and become an invalid vkCmdSetScissor in the renderer. Measured in 64
    // bits, where the sum cannot itself overflow.
    constexpr std::int64_t scissorLimit = std::numeric_limits<std::int32_t>::max();
    if (static_cast<std::int64_t>(clip.x) + clip.width > scissorLimit ||
        static_cast<std::int64_t>(clip.y) + clip.height > scissorLimit) {
        return err(DrawError::EmptyClip);
    }
    if (noClip(clip_)) {
        clip_ = clip;
        return {};
    }
    // In 64 bits: right() and bottom() of a rectangle near the top of Px's range would overflow.
    const std::int64_t left = std::max<std::int64_t>(clip.x, clip_.x);
    const std::int64_t top = std::max<std::int64_t>(clip.y, clip_.y);
    const std::int64_t right = std::min(static_cast<std::int64_t>(clip.x) + clip.width,
                                        static_cast<std::int64_t>(clip_.x) + clip_.width);
    const std::int64_t bottom = std::min(static_cast<std::int64_t>(clip.y) + clip.height,
                                         static_cast<std::int64_t>(clip_.y) + clip_.height);
    if (right <= left || bottom <= top) {
        return err(DrawError::EmptyClip);
    }
    clip_ = mdux::core::Rect{.x = static_cast<mdux::core::Px>(left),
                             .y = static_cast<mdux::core::Px>(top),
                             .width = static_cast<mdux::core::Px>(right - left),
                             .height = static_cast<mdux::core::Px>(bottom - top)};
    return {};
}

ResultVoid<DrawError> DrawList::appendQuad(const std::array<UiVertex, 4>& corners) noexcept {
    return appendMesh(corners, quadIndices);
}

ResultVoid<DrawError> DrawList::appendMesh(std::span<const UiVertex> vertices,
                                           std::span<const Index> indices) noexcept {
    auto slot = reserveMesh(static_cast<std::uint32_t>(vertices.size()), static_cast<std::uint32_t>(indices.size()));
    if (!slot.has_value()) {
        return err(slot.error());
    }
    std::ranges::copy(vertices, slot->vertices.begin());
    std::ranges::copy(indices, slot->indices.begin());
    commitMesh(*slot);
    return {};
}

Result<DrawList::MeshSlot, DrawError> DrawList::reserveMesh(std::uint32_t vertexCount,
                                                            std::uint32_t indexCount) noexcept {
    // Subtraction against remaining capacity, never addition against the limit: with counts near
    // the top of their range an addition could wrap and read as acceptable.
    if (budget_.maxVertices - vertexCount_ < vertexCount) {
        return err(DrawError::VertexBudgetExceeded);
    }
    if (budget_.maxIndices - indexCount_ < indexCount) {
        return err(DrawError::IndexBudgetExceeded);
    }

    // A new command is needed when nothing has been recorded yet, or when the clip changed since
    // the current command started.
    const bool needsCommand =
        commandCount_ == 0 || commands_[commandCount_ - 1].clip != clip_;
    if (needsCommand && commandCount_ == budget_.maxCommands) {
        return err(DrawError::CommandBudgetExceeded);
    }
    return MeshSlot{.vertices = vertices_.subspan(vertexCount_, vertexCount),
                    .indices = indices_.subspan(indexCount_, indexCount),
                    .newCommand = needsCommand};
}

void DrawList::commitMesh(const MeshSlot& slot) noexcept {
    // Nothing here can fail, so the list never holds a half-recorded primitive. reserveMesh()
    // bounded vertexCount_ + the slot's vertices by maxVertices <= 65536, so every rebased index
    // fits the 16-bit Index.
    const std::uint32_t baseVertex = vertexCount_;
    for (Index& index : slot.indices) {
        index = static_cast<Index>(baseVertex + index);
    }

    const auto addedIndices = static_cast<std::uint32_t>(slot.indices.size());
    if (slot.newCommand) {
        commands_[commandCount_] =
            DrawCommand{.firstIndex = indexCount_, .indexCount = addedIndices, .clip = clip_};
        ++commandCount_;
    } else {
        commands_[commandCount_ - 1].indexCount += addedIndices;
    }

    vertexCount_ += static_cast<std::uint32_t>(slot.vertices.size());
    indexCount_ += addedIndices;
}

}  // namespace mdux::draw
