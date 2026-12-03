// SPDX-License-Identifier: EUPL-1.2
// Author: Ambroise Leclerc
// Created: 2026-08-16
//
// MduX — mdux.tools.medui.layout
// Role: Integer-only Vertical/Row layout resolution.
// Zone: host-tool | Alloc: unrestricted | Throws: allowed
// Compliance: ADR-004 Trust zones in C++ (host tools zone)
// Compliance: ADR-011 The deterministic `.medui` compile boundary
// LLM: Read tests/medui/LayoutTests.cpp first. Arithmetic stays integer-only and bounded; a float or unchecked add
//      makes the same screen resolve to different rectangles on different hosts.

module;

module mdux.tools.medui.layout;

import std;
import mdux.tools.cli;
import mdux.tools.medui.ast;
import mdux.tools.medui.diagnostics;

namespace mdux::tools::medui {

namespace {

/// Finds a named field on one component.
[[nodiscard]] const ast::Field* fieldFor(const ast::Node& node, std::string_view name) noexcept {
    const auto found = std::ranges::find(node.fields, name, &ast::Field::name);
    return found == node.fields.end() ? nullptr : &*found;
}

/// Finds a named field in an arbitrary field list.
[[nodiscard]] const ast::Field* fieldFor(std::span<const ast::Field> fields, std::string_view name) noexcept {
    const auto found = std::ranges::find(fields, name, &ast::Field::name);
    return found == fields.end() ? nullptr : &*found;
}

/// Returns a field value, failing loudly if semantic validation was bypassed.
[[nodiscard]] const ast::Value& valueOf(const ast::Field& field) {
    if (field.value == nullptr) {
        throw std::logic_error(std::format("layout received null value for field '{}'", field.name));
    }
    return *field.value;
}

/// Returns a validated component identifier.
[[nodiscard]] std::string idOf(const ast::Node& node) {
    const ast::Field* field = fieldFor(node, "id");
    if (field == nullptr || field->value == nullptr || field->value->kind != ast::ValueKind::Identifier || field->value->text.empty()) {
        throw std::logic_error(std::format("layout received component '{}' without a validated id", node.component));
    }
    return field->value->text;
}

/// Returns the authored `id` *value* position, falling back for malformed directly-built ASTs.
/// Matches the parser's MEDUI-E014 anchor and the shared conformance corpus: the duplicated name
/// itself, not the `id` keyword.
[[nodiscard]] ast::Position idFieldPosition(const ast::Node& node) noexcept {
    if (const ast::Field* field = fieldFor(node, "id")) {
        return field->value != nullptr ? field->value->position : field->namePosition;
    }
    return node.position;
}

/// Returns a validated size field.
[[nodiscard]] const ast::Size& sizeOf(const ast::Node& node, std::string_view name) {
    const ast::Field* field = fieldFor(node, name);
    if (field == nullptr || field->value == nullptr || field->value->kind != ast::ValueKind::Size) {
        throw std::logic_error(std::format("layout received component '{}' without validated field '{}'", node.component, name));
    }
    return field->value->size;
}

/// Returns an optional validated position field.
[[nodiscard]] const ast::Point* positionOf(const ast::Node& node) {
    const ast::Field* field = fieldFor(node, "position");
    if (field == nullptr) {
        return nullptr;
    }
    if (field->value == nullptr || field->value->kind != ast::ValueKind::Point) {
        throw std::logic_error(std::format("layout received component '{}' with an unvalidated position", node.component));
    }
    return &field->value->point;
}

/// Returns the source position used for a positioned-node diagnostic.
[[nodiscard]] ast::Position positionFieldPosition(const ast::Node& node) noexcept {
    if (const ast::Field* field = fieldFor(node, "position")) {
        return field->namePosition;
    }
    return node.position;
}

/// Whether a component holds children. `Row` is the pinned container; the others are local
/// extensions (A2-DRAFT-A6).
[[nodiscard]] bool isContainer(const ast::Node& node) noexcept {
    return node.component == "Row" || node.component == "Column" || node.component == "Grid" || node.component == "Overlay";
}

/// The most containers one node may sit inside; the parser enforces it for parsed sources, and
/// layout checks it again for a directly-built AST.
constexpr std::size_t maxContainerDepth = 4;

/// A child's width. A `Row` carries no `width`: it spans whatever its parent gives it, which is
/// `Fill`, so the rest of the solver can treat every node alike.
[[nodiscard]] ast::Size widthOf(const ast::Node& node) {
    if (node.component == "Row" && fieldFor(node, "width") == nullptr) {
        return ast::Size{.fill = true, .pixels = 0, .position = node.position};
    }
    return sizeOf(node, "width");
}

/// Offset of a `size`-wide item inside `extent` by a logical `Start | Center | End` placement.
/// Integer division rounds toward the start edge, so the same screen resolves identically on
/// every host; `Start` is the logical leading edge, which F5 will mirror for right-to-left locales.
[[nodiscard]] std::int64_t placed(std::string_view where, std::int64_t extent, std::int64_t size) noexcept {
    if (where == "End" || where == "Bottom") {
        return extent - size;
    }
    if (where == "Center") {
        return (extent - size) / 2;
    }
    return 0;
}

/// Tests complete rectangle containment without overflow-prone edge addition.
[[nodiscard]] bool contains(LayoutRect outer, LayoutRect inner) noexcept {
    if (inner.x < outer.x || inner.y < outer.y || inner.width < 0 || inner.height < 0) {
        return false;
    }
    const std::int64_t relativeX = inner.x - outer.x;
    const std::int64_t relativeY = inner.y - outer.y;
    return relativeX <= outer.width && relativeY <= outer.height && inner.width <= outer.width - relativeX && inner.height <= outer.height - relativeY;
}

/// Tests strict AABB overlap; touching edges are legal adjacency.
[[nodiscard]] bool overlaps(LayoutRect first, LayoutRect second) noexcept {
    // All accepted rectangles are non-negative and surface-contained, so these additions cannot
    // overflow. Shared edges are adjacency, not overlap.
    return first.x < second.x + second.width && second.x < first.x + first.width && first.y < second.y + second.height && second.y < first.y + first.height;
}

/// One fail-closed, integer-only layout pass.
class Solver {
public:
    /// Captures the diagnostic path and build-selected surface.
    Solver(std::string file, LayoutInputs inputs)
        : file_{std::move(file)},
          inputs_{inputs},
          result_{.surfaceWidth = inputs.surfaceWidth, .surfaceHeight = inputs.surfaceHeight, .nodes = {}, .diagnostics = {}} { }

    /// Resolves one semantically valid screen, returning no nodes on any diagnostic.
    [[nodiscard]] LayoutResult run(const ast::Screen& screen) {
        assertContainerTree(screen.nodes, 0, false);
        if (!preflightPositionedFill(screen.nodes)) {
            return std::move(result_);
        }
        if (!preflightPositiveDimensions(screen.nodes)) {
            return std::move(result_);
        }
        if (!readSurface(screen) || !readLayout(screen)) {
            return std::move(result_);
        }

        const LayoutRect content{.x = padding_, .y = padding_, .width = inputs_.surfaceWidth - 2 * padding_, .height = inputs_.surfaceHeight - 2 * padding_};

        std::vector<const ast::Node*> flow;
        for (const ast::Node& node : screen.nodes) {
            if (isContainer(node) || positionOf(node) == nullptr) {
                flow.push_back(&node);
            }
        }

        std::vector<ast::Size> heights;
        heights.reserve(flow.size());
        for (const ast::Node* node : flow) {
            heights.push_back(sizeOf(*node, "height"));
        }
        const auto resolvedHeights = resolveAxis(heights, content.height, spacing_, screen.layoutPosition, "vertical layout");
        if (!resolvedHeights) {
            return std::move(result_);
        }

        std::int64_t cursorY   = content.y;
        std::size_t  flowIndex = 0;
        for (const ast::Node& node : screen.nodes) {
            if (const ast::Point* position = positionOf(node)) {
                const LayoutRect bounds{.x = position->x, .y = position->y, .width = fixedSize(node, "width"), .height = fixedSize(node, "height")};
                if (!contains(content, bounds)) {
                    // MEDUI-E051 (layout overflow): a positioned node has left its containing box.
                    // Distinct from MEDUI-E052, which is a flow node the surface itself cannot hold
                    // (`spec/component-model.md`, "Resource identifiers"/positioning).
                    report(Code::LayoutOverflow,
                           positionFieldPosition(node),
                           std::format("positioned component '{}' does not fit inside the padded surface", idOf(node)));
                    return std::move(result_);
                }
                appendLeaf(node, bounds, true);
                continue;
            }

            const ast::Size&   width         = widthOf(node);
            const std::int64_t resolvedWidth = width.fill ? content.width : width.pixels;
            if (resolvedWidth <= 0) {
                // A non-positive resolved width; preflightPositiveDimensions already rejects a
                // fixed one, so this is the degenerate content box. MEDUI-E051, as elsewhere.
                report(Code::LayoutOverflow, width.position, std::format("component '{}' has no room in the padded surface", idOf(node)));
                return std::move(result_);
            }
            if (resolvedWidth > content.width) {
                // MEDUI-E052 (surface exceeded): a top-level flow node is wider than the padded
                // surface can hold. A node overflowing a nested container (a Row child, a Fill with
                // no room) is MEDUI-E051 and reported on those paths.
                report(Code::SurfaceExceeded, width.position, std::format("component '{}' is wider than the padded surface", idOf(node)));
                return std::move(result_);
            }
            const LayoutRect bounds{.x = content.x, .y = cursorY, .width = resolvedWidth, .height = (*resolvedHeights)[flowIndex]};
            if (!place(node, bounds, false, 1)) {
                return std::move(result_);
            }
            cursorY += bounds.height + spacing_;
            ++flowIndex;
        }

        if (!validateUniqueIds() || !validatePositionedOverlap()) {
            return std::move(result_);
        }
        return std::move(result_);
    }

private:
    /// Enforces the parser's container rules for directly-built ASTs too: only a container has
    /// children, nesting is bounded, and a Row never sits under a Row.
    void assertContainerTree(std::span<const ast::Node> nodes, std::size_t depth, bool insideRow) const {
        for (const ast::Node& node : nodes) {
            if (!isContainer(node)) {
                if (!node.children.empty()) {
                    throw std::logic_error(std::format("layout received children on non-container component '{}'", node.component));
                }
                continue;
            }
            if (depth + 1 > maxContainerDepth) {
                throw std::logic_error("layout received containers nested deeper than the bound; the parser must reject it before layout");
            }
            if (node.component == "Row" && insideRow) {
                throw std::logic_error("layout received a nested Row; the parser must reject it before layout");
            }
            assertContainerTree(node.children, depth + 1, insideRow || node.component == "Row");
        }
    }

    /// Rejects the contradictory out-of-flow `position` plus `Fill` combination.
    bool preflightPositionedFill(std::span<const ast::Node> nodes) {
        for (const ast::Node& node : nodes) {
            if (positionOf(node) != nullptr && (sizeOf(node, "width").fill || sizeOf(node, "height").fill)) {
                // MEDUI-E054 since MedUI 0.2.0, distinct from MEDUI-E051 (`spec/component-model.md`,
                // "Resource identifiers"/positioning): nothing overflowed, the node's geometry
                // simply cannot be resolved out of flow. Detected before axis resolution.
                report(Code::PositionRequiresFixedSize,
                       positionFieldPosition(node),
                       std::format("component '{}': position requires fixed width and height; "
                                   "Fill is flow-only",
                                   idOf(node)));
                return false;
            }
            if (!preflightPositionedFill(node.children)) {
                return false;
            }
        }
        return true;
    }

    /// Rejects zero-sized fixed component dimensions before any rectangle is emitted.
    bool preflightPositiveDimensions(std::span<const ast::Node> nodes) {
        for (const ast::Node& node : nodes) {
            const auto check = [&](std::string_view name) {
                const ast::Size& size = sizeOf(node, name);
                if (!size.fill && size.pixels <= 0) {
                    report(Code::LayoutOverflow, size.position, std::format("component '{}' {} must be greater than zero", idOf(node), name));
                    return false;
                }
                return true;
            };

            // A Row has no width of its own; every other component has both.
            const bool sized = node.component == "Row" ? check("height") : check("width") && check("height");
            if (!sized || !preflightPositiveDimensions(node.children)) {
                return false;
            }
        }
        return true;
    }

    /// Validates build dimensions and an optional authored surface pin.
    bool readSurface(const ast::Screen& screen) {
        if (inputs_.surfaceWidth <= 0 || inputs_.surfaceHeight <= 0 || inputs_.surfaceWidth > std::numeric_limits<std::int32_t>::max()
            || inputs_.surfaceHeight > std::numeric_limits<std::int32_t>::max()) {
            report(Code::SurfaceExceeded, screen.position, "build surface dimensions must be positive 32-bit pixel values");
            return false;
        }
        if (screen.surface && (screen.surface->x != inputs_.surfaceWidth || screen.surface->y != inputs_.surfaceHeight)) {
            report(Code::SurfaceExceeded,
                   screen.surface->position,
                   std::format("declared surface {}x{} does not match build surface {}x{}",
                               screen.surface->x,
                               screen.surface->y,
                               inputs_.surfaceWidth,
                               inputs_.surfaceHeight));
            return false;
        }
        return true;
    }

    /// Reads Vertical layout configuration and rejects an empty padded content box.
    bool readLayout(const ast::Screen& screen) {
        if (screen.layoutKind != "Vertical") {
            report(Code::ForbiddenConstruct,
                   screen.layoutPosition,
                   "the bounded layout solver accepts Vertical screens; Row supplies the only "
                   "horizontal grouping");
            return false;
        }
        const auto readPixel = [&](std::string_view name, std::int64_t defaultValue, std::int64_t& destination) {
            const ast::Field* field = fieldFor(screen.layout, name);
            if (field == nullptr) {
                destination = defaultValue;
                return true;
            }
            const ast::Value& value = valueOf(*field);
            if (value.kind != ast::ValueKind::Size || value.size.fill || value.size.pixels < 0) {
                report(Code::LayoutOverflow, value.position, std::format("layout {} must be a non-negative pixel size", name));
                return false;
            }
            destination = value.size.pixels;
            return true;
        };
        if (!readPixel("spacing", 0, spacing_) || !readPixel("padding", 0, padding_)) {
            return false;
        }
        if (padding_ >= inputs_.surfaceWidth - padding_ || padding_ >= inputs_.surfaceHeight - padding_) {
            report(Code::SurfaceExceeded, screen.layoutPosition, "layout padding leaves no surface content box");
            return false;
        }
        return true;
    }

    /// Resolves fixed and Fill sizes using TrustSC's equal-share rule; any remainder stays unused.
    [[nodiscard]] std::optional<std::vector<std::int64_t>>
    resolveAxis(std::span<const ast::Size> dimensions, std::int64_t available, std::int64_t spacing, ast::Position position, std::string_view context) {
        const std::int64_t gaps = dimensions.empty() ? 0 : static_cast<std::int64_t>(dimensions.size() - 1);
        if (spacing > 0 && gaps > (available / spacing)) {
            report(Code::LayoutOverflow, position, std::format("{} spacing exceeds its available space", context));
            return std::nullopt;
        }
        const std::int64_t spacingTotal = spacing * gaps;
        std::int64_t       fixedTotal   = 0;
        std::int64_t       fillCount    = 0;
        for (const ast::Size& dimension : dimensions) {
            if (dimension.fill) {
                ++fillCount;
                continue;
            }
            if (dimension.pixels <= 0 || dimension.pixels > available - spacingTotal - fixedTotal) {
                report(Code::LayoutOverflow, dimension.position, std::format("{} exceeds its available space", context));
                return std::nullopt;
            }
            fixedTotal += dimension.pixels;
        }
        const std::int64_t remaining = available - spacingTotal - fixedTotal;
        const std::int64_t fillSize  = fillCount == 0 ? 0 : remaining / fillCount;
        if (fillCount > 0 && fillSize <= 0) {
            report(Code::LayoutOverflow, position, std::format("Fill items in {} have no remaining space", context));
            return std::nullopt;
        }

        std::vector<std::int64_t> result;
        result.reserve(dimensions.size());
        for (const ast::Size& dimension : dimensions) {
            result.push_back(dimension.fill ? fillSize : dimension.pixels);
        }
        return result;
    }

    /// Reads a container's optional non-negative `spacing`.
    [[nodiscard]] std::optional<std::int64_t> spacingOf(const ast::Node& container) {
        const ast::Field* field = fieldFor(container, "spacing");
        if (field == nullptr) {
            return 0;
        }
        const ast::Value& value = valueOf(*field);
        if (value.kind != ast::ValueKind::Size || value.size.fill || value.size.pixels < 0) {
            report(Code::LayoutOverflow,
                   value.position,
                   std::format("{} '{}' spacing must be a non-negative pixel size", container.component, idOf(container)));
            return std::nullopt;
        }
        return value.size.pixels;
    }

    /// The identifier a container's optional `align`, `distribute` or `valign` names, or `fallback`.
    [[nodiscard]] static std::string_view choiceOf(const ast::Node& container, std::string_view name, std::string_view fallback) {
        const ast::Field* field = fieldFor(container, name);
        if (field == nullptr || field->value == nullptr || field->value->kind != ast::ValueKind::Identifier) {
            return fallback;
        }
        return field->value->text;
    }

    /// Places one node at `bounds`: a leaf is appended, a container emits its background and then
    /// resolves its children inside `bounds`. `depth` counts the containers around the node,
    /// itself included.
    bool place(const ast::Node& node, LayoutRect bounds, bool positioned, std::size_t depth) {
        if (!isContainer(node)) {
            appendLeaf(node, bounds, positioned);
            return true;
        }
        const std::string id = idOf(node);
        if (fieldFor(node, "background") != nullptr) {
            result_.nodes.push_back(
                ResolvedNode{.id = id + "-background", .component = "Panel", .bounds = bounds, .source = node, .positioned = false, .synthetic = true});
            groups_.push_back(overlays_);
        }
        const auto spacing = spacingOf(node);
        if (!spacing) {
            return false;
        }
        const bool overlay = node.component == "Overlay";
        if (overlay) {
            overlays_.emplace_back(overlayCount_++, 0);
        }
        bool ok = false;
        if (node.component == "Row") {
            ok = resolveRow(node, bounds, *spacing, depth);
        } else if (node.component == "Column") {
            ok = resolveColumn(node, bounds, *spacing, depth);
        } else if (node.component == "Grid") {
            ok = resolveGrid(node, bounds, *spacing, depth);
        } else {
            ok = resolveOverlay(node, bounds, depth);
        }
        if (overlay) {
            overlays_.pop_back();
        }
        return ok;
    }

    /// Places a positioned child at its absolute coordinates, which must lie inside `bounds`.
    bool placePositioned(const ast::Node& child, const ast::Point& position, LayoutRect bounds, const ast::Node& parent) {
        const LayoutRect childBounds{.x = position.x, .y = position.y, .width = fixedSize(child, "width"), .height = fixedSize(child, "height")};
        if (!contains(bounds, childBounds)) {
            report(Code::LayoutOverflow,
                   positionFieldPosition(child),
                   std::format("component '{}' escapes {} '{}'", idOf(child), parent.component, idOf(parent)));
            return false;
        }
        appendLeaf(child, childBounds, true);
        return true;
    }

    /// Resolves a child's size along one axis against the room its parent gives it; `Fill` takes it all.
    [[nodiscard]] std::optional<std::int64_t>
    extentOf(const ast::Node& child, const ast::Size& size, std::int64_t room, std::string_view what, const ast::Node& parent) {
        const std::int64_t resolved = size.fill ? room : size.pixels;
        if (resolved <= 0 || resolved > room) {
            report(Code::LayoutOverflow, size.position, std::format("component '{}' is {} {} '{}'", idOf(child), what, parent.component, idOf(parent)));
            return std::nullopt;
        }
        return resolved;
    }

    /// Resolves one Row: its children left to right, in the logical start-to-end direction.
    bool resolveRow(const ast::Node& row, LayoutRect bounds, std::int64_t rowSpacing, std::size_t depth) {
        const std::string rowId = idOf(row);

        std::vector<ast::Size> widths;
        for (const ast::Node& child : row.children) {
            if (positionOf(child) == nullptr) {
                widths.push_back(widthOf(child));
            }
        }
        const auto resolvedWidths = resolveAxis(widths, bounds.width, rowSpacing, row.position, std::format("Row '{}'", rowId));
        if (!resolvedWidths) {
            return false;
        }

        std::int64_t cursorX   = bounds.x;
        std::size_t  flowIndex = 0;
        for (const ast::Node& child : row.children) {
            if (const ast::Point* position = positionOf(child)) {
                if (!placePositioned(child, *position, bounds, row)) {
                    return false;
                }
                continue;
            }

            const ast::Size&   height         = sizeOf(child, "height");
            const std::int64_t resolvedHeight = height.fill ? bounds.height : height.pixels;
            if (resolvedHeight <= 0 || resolvedHeight > bounds.height) {
                report(Code::LayoutOverflow, height.position, std::format("component '{}' is taller than Row '{}'", idOf(child), rowId));
                return false;
            }
            const LayoutRect childBounds{.x = cursorX, .y = bounds.y, .width = (*resolvedWidths)[flowIndex], .height = resolvedHeight};
            if (!place(child, childBounds, false, depth + 1)) {
                return false;
            }
            cursorX += childBounds.width + rowSpacing;
            ++flowIndex;
        }
        return true;
    }

    /// Resolves one Column: children top to bottom, `distribute` placing the free space on the
    /// main axis and `align` each child on the cross axis.
    bool resolveColumn(const ast::Node& column, LayoutRect bounds, std::int64_t spacing, std::size_t depth) {
        std::vector<ast::Size> heights;
        for (const ast::Node& child : column.children) {
            if (positionOf(child) == nullptr) {
                heights.push_back(sizeOf(child, "height"));
            }
        }
        const auto resolved = resolveAxis(heights, bounds.height, spacing, column.position, std::format("Column '{}'", idOf(column)));
        if (!resolved) {
            return false;
        }

        // Free space exists only when nothing is `Fill`: a Fill child takes all of it. The shares
        // are integer, and an indivisible remainder stays at the end, as for Fill.
        const bool             hasFill = std::ranges::any_of(heights, &ast::Size::fill);
        const std::int64_t     count   = static_cast<std::int64_t>(resolved->size());
        const std::int64_t     used    = std::accumulate(resolved->begin(), resolved->end(), std::int64_t{0}) + (count > 0 ? spacing * (count - 1) : 0);
        const std::int64_t     free    = hasFill ? 0 : bounds.height - used;
        const std::string_view how     = choiceOf(column, "distribute", "Start");
        std::int64_t           cursorY = bounds.y;
        std::int64_t           extra   = 0;
        if (how == "Center") {
            cursorY += free / 2;
        } else if (how == "End") {
            cursorY += free;
        } else if (how == "SpaceBetween" && count > 1) {
            extra = free / (count - 1);
        }

        const std::string_view align     = choiceOf(column, "align", "Start");
        std::size_t            flowIndex = 0;
        for (const ast::Node& child : column.children) {
            if (const ast::Point* position = positionOf(child)) {
                if (!placePositioned(child, *position, bounds, column)) {
                    return false;
                }
                continue;
            }
            const auto width = extentOf(child, widthOf(child), bounds.width, "wider than", column);
            if (!width) {
                return false;
            }
            const LayoutRect childBounds{.x = bounds.x + placed(align, bounds.width, *width), .y = cursorY, .width = *width, .height = (*resolved)[flowIndex]};
            if (!place(child, childBounds, false, depth + 1)) {
                return false;
            }
            cursorY += childBounds.height + spacing + extra;
            ++flowIndex;
        }
        return true;
    }

    /// Resolves one Grid: `columns` equal tracks, children filling cells in row-major order. Cell
    /// sizes are integer shares; an indivisible remainder stays unused, as for Fill.
    bool resolveGrid(const ast::Node& grid, LayoutRect bounds, std::int64_t spacing, std::size_t depth) {
        const std::string id    = idOf(grid);
        const ast::Field* field = fieldFor(grid, "columns");
        if (field == nullptr || field->value == nullptr || field->value->kind != ast::ValueKind::Number || field->value->number <= 0) {
            throw std::logic_error(std::format("layout received Grid '{}' without a validated columns count", id));
        }
        const std::int64_t columns = field->value->number;

        std::int64_t flowCount = 0;
        for (const ast::Node& child : grid.children) {
            flowCount += positionOf(child) == nullptr ? 1 : 0;
        }
        const std::int64_t rows = flowCount == 0 ? 1 : flowCount / columns + (flowCount % columns == 0 ? 0 : 1);

        // `spacing * gaps` is checked by division so it cannot overflow before it is compared.
        const auto fits = [&](std::int64_t gaps, std::int64_t room) {
            return spacing == 0 || gaps <= room / spacing;
        };
        if (!fits(columns - 1, bounds.width) || !fits(rows - 1, bounds.height)) {
            report(Code::LayoutOverflow, field->namePosition, std::format("Grid '{}' spacing exceeds its available space", id));
            return false;
        }
        const std::int64_t cellWidth  = (bounds.width - spacing * (columns - 1)) / columns;
        const std::int64_t cellHeight = (bounds.height - spacing * (rows - 1)) / rows;
        if (cellWidth <= 0 || cellHeight <= 0) {
            report(Code::LayoutOverflow, field->namePosition, std::format("Grid '{}' has no room for {} column(s) and {} row(s)", id, columns, rows));
            return false;
        }

        const std::string_view align = choiceOf(grid, "align", "Start");
        std::int64_t           index = 0;
        for (const ast::Node& child : grid.children) {
            if (const ast::Point* position = positionOf(child)) {
                if (!placePositioned(child, *position, bounds, grid)) {
                    return false;
                }
                continue;
            }
            const auto width  = extentOf(child, widthOf(child), cellWidth, "wider than a cell of", grid);
            const auto height = extentOf(child, sizeOf(child, "height"), cellHeight, "taller than a cell of", grid);
            if (!width || !height) {
                return false;
            }
            const std::int64_t column = index % columns;
            const std::int64_t row    = index / columns;
            const LayoutRect   childBounds{.x      = bounds.x + column * (cellWidth + spacing) + placed(align, cellWidth, *width),
                                           .y      = bounds.y + row * (cellHeight + spacing),
                                           .width  = *width,
                                           .height = *height};
            if (!place(child, childBounds, false, depth + 1)) {
                return false;
            }
            ++index;
        }
        return true;
    }

    /// Resolves one Overlay: every child is placed over the same box, by `align` and `valign`.
    /// Children overlap by design; that is what an Overlay is for.
    bool resolveOverlay(const ast::Node& overlay, LayoutRect bounds, std::size_t depth) {
        const std::string_view align  = choiceOf(overlay, "align", "Start");
        const std::string_view valign = choiceOf(overlay, "valign", "Top");
        std::size_t            branch = 0;
        for (const ast::Node& child : overlay.children) {
            // Everything under one child of this Overlay is one branch; only different branches
            // are meant to overlap, so two nodes inside the same branch are still checked.
            overlays_.back().second = branch++;
            if (const ast::Point* position = positionOf(child)) {
                if (!placePositioned(child, *position, bounds, overlay)) {
                    return false;
                }
                continue;
            }
            const auto width  = extentOf(child, widthOf(child), bounds.width, "wider than", overlay);
            const auto height = extentOf(child, sizeOf(child, "height"), bounds.height, "taller than", overlay);
            if (!width || !height) {
                return false;
            }
            const LayoutRect childBounds{.x      = bounds.x + placed(align, bounds.width, *width),
                                         .y      = bounds.y + placed(valign, bounds.height, *height),
                                         .width  = *width,
                                         .height = *height};
            if (!place(child, childBounds, false, depth + 1)) {
                return false;
            }
        }
        return true;
    }

    /// Returns a positioned node's fixed size after preflight validation.
    [[nodiscard]] std::int64_t fixedSize(const ast::Node& node, std::string_view name) const {
        const ast::Size& size = sizeOf(node, name);
        if (size.fill) {
            throw std::logic_error("positioned Fill reached layout after the preflight check");
        }
        return size.pixels;
    }

    /// Appends an owned authored leaf to the flat result.
    void appendLeaf(const ast::Node& node, LayoutRect bounds, bool positioned) {
        result_.nodes.push_back(
            ResolvedNode{.id = idOf(node), .component = node.component, .bounds = bounds, .source = node, .positioned = positioned, .synthetic = false});
        groups_.push_back(overlays_);
    }

    /// Rechecks identifiers after synthetic background nodes have been added.
    bool validateUniqueIds() {
        std::map<std::string_view, ast::Position> seen;
        for (const ResolvedNode& node : result_.nodes) {
            const ast::Position idPosition  = idFieldPosition(node.source);
            const auto [previous, inserted] = seen.emplace(node.id, idPosition);
            if (!inserted) {
                report(Code::DuplicateNodeId,
                       idPosition,
                       std::format("resolved node id '{}' is already used at line {}, column {}", node.id, previous->second.line, previous->second.column));
                return false;
            }
        }
        return true;
    }

    /// Rejects overlap involving a positioned node; synthetic backgrounds are underlays.
    bool validatePositionedOverlap() {
        for (std::size_t first = 0; first < result_.nodes.size(); ++first) {
            for (std::size_t second = first + 1; second < result_.nodes.size(); ++second) {
                const ResolvedNode& a = result_.nodes[first];
                const ResolvedNode& b = result_.nodes[second];
                if (a.synthetic || b.synthetic || (!a.positioned && !b.positioned) || !overlaps(a.bounds, b.bounds)) {
                    continue;
                }
                // Two nodes under different children of the same Overlay are meant to overlap.
                const auto& branchesA = groups_[first];
                const auto& branchesB = groups_[second];
                if (std::ranges::any_of(branchesA, [&branchesB](const auto& under) {
                        return std::ranges::any_of(branchesB, [&under](const auto& other) {
                            return other.first == under.first && other.second != under.second;
                        });
                    })) {
                    continue;
                }
                const ResolvedNode& positioned = a.positioned ? a : b;
                const ResolvedNode& other      = a.positioned ? b : a;
                report(Code::LayoutOverflow,
                       positionFieldPosition(positioned.source),
                       std::format("positioned component '{}' overlaps component '{}'", positioned.id, other.id));
                return false;
            }
        }
        return true;
    }

    /// Records one finding and discards every partial rectangle produced before it.
    void report(Code code, ast::Position position, std::string message) {
        result_.nodes.clear();
        result_.diagnostics.push_back(diagnose(code, file_, position.line, position.column, std::move(message)));
    }

    std::string  file_;
    LayoutInputs inputs_{};
    LayoutResult result_{};
    std::int64_t spacing_{0};
    std::int64_t padding_{0};
    /// The Overlays around the node being placed, and for each emitted node the ones it was under.
    std::vector<std::pair<std::size_t, std::size_t>>              overlays_;
    std::vector<std::vector<std::pair<std::size_t, std::size_t>>> groups_;
    std::size_t                                                   overlayCount_{0};
};

}  // namespace

/// Implements the public layout-module entry point.
LayoutResult resolveLayout(const ast::Screen& screen, std::string file, LayoutInputs inputs) {
    return Solver{std::move(file), inputs}.run(screen);
}

}  // namespace mdux::tools::medui
