#include "visor/ui/widgets/tree_view/tree_view.hpp"

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/key_words.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/widgets/list_view/list_view.hpp"

#include <cstddef>
#include <cstdint>
#include <limits>
#include <span>
#include <utility>

namespace visor::ui {
namespace {

[[nodiscard]] bool valid_rows(std::span<const ViewRow> rows) noexcept {
    if (rows.size() > std::numeric_limits<int>::max()) {
        return false;
    }
    int previous = -1;
    for (const auto& row : rows) {
        if (row.depth < 0 || row.depth > previous + 1) {
            return false;
        }
        previous = row.depth;
    }
    return true;
}

} // namespace

TreeView::TreeView(base::RectI bounds, const draw::MonoFont& font, int row_height,
                   int scale) noexcept
    : RowView{bounds, font, row_height, scale} {}

bool TreeView::set_rows(std::span<ViewRow> rows, std::span<int> indices) noexcept {
    if (indices.size() < rows.size() || !valid_rows(rows)) {
        nodes_ = {};
        scratch_ = {};
        project({}, {}, -1);
        return false;
    }
    nodes_ = rows;
    scratch_ = indices;
    rebuild(selected());
    return true;
}

void TreeView::rebuild(int selection) noexcept {
    // A closed branch hides the whole contiguous run of deeper rows. Its index
    // is the last one emitted, so it also replaces any selection in that run.
    std::size_t count = 0;
    int closed_at = std::numeric_limits<int>::max();
    for (std::size_t i = 0; i < nodes_.size(); ++i) {
        const auto& node = nodes_[i];
        if (node.depth <= closed_at) {
            scratch_[count++] = static_cast<int>(i);
            closed_at = node.expanded ? std::numeric_limits<int>::max() : node.depth;
        } else if (std::cmp_equal(selection, i)) {
            selection = scratch_[count - 1];
        }
    }
    project(nodes_, scratch_.first(count), selection);
}

bool TreeView::expanded(int index) const noexcept {
    return is_branch(index) && nodes_[static_cast<std::size_t>(index)].expanded;
}

void TreeView::set_expanded(int index, bool open) noexcept {
    if (position_of(index) >= 0 && is_branch(index) && expanded(index) != open) {
        nodes_[static_cast<std::size_t>(index)].expanded = open;
        rebuild(selected());
    }
}

void TreeView::on_content_down(base::PointI point, host::Modifiers /*modifiers*/) noexcept {
    const int index = source_at(point.y / row_height());
    if (is_branch(index) && disclosure(index).contains({point.x, 0})) {
        auto& node = nodes_[static_cast<std::size_t>(index)];
        node.expanded = !node.expanded;
        rebuild(index);
    } else {
        select(index);
    }
}

void TreeView::on_key_down(std::uint32_t code, host::Modifiers modifiers) noexcept {
    if (code != host::kKeyLeft && code != host::kKeyRight) {
        RowView::on_key_down(code, modifiers);
        return;
    }
    const int index = selected();
    if (index < 0) {
        select(source_at(0));
    } else if (code == host::kKeyRight) {
        if (expanded(index)) {
            select(index + 1);
        } else if (is_branch(index)) {
            set_expanded(index, true);
        } else {
            select(index);
        }
    } else if (expanded(index)) {
        set_expanded(index, false);
    } else {
        const int depth = nodes_[static_cast<std::size_t>(index)].depth;
        int parent = index;
        if (depth > 0) {
            while (parent > 0 && nodes_[static_cast<std::size_t>(parent)].depth >= depth) {
                --parent;
            }
        }
        select(parent);
    }
}

} // namespace visor::ui
