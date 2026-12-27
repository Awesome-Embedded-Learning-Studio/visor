/**
 * @file tree_view.hpp
 * @brief A collapsible preorder table with caller-supplied visible indices.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/widgets/list_view/list_view.hpp"

#include <cstdint>
#include <span>

namespace visor::ui {

/**
 * @brief A forest of borrowed rows in preorder, with roots at depth zero.
 *
 * The view updates expansion flags in the source. Rebind after external edits.
 * Each tree needs independent index storage. Binding and folding take one linear
 * pass; drawing and hit testing index the visible rows directly.
 */
class TreeView final : public RowView {
  public:
    /** @brief Borrows the font and sizes the rows in physical pixels. */
    TreeView(base::RectI bounds, const draw::MonoFont& font, int row_height,
             int scale = 1) noexcept;
    /**
     * @brief Borrows rows, text and scratch space until replaced. Supply one int per row.
     * @return False and an empty view for insufficient space, negative depths or skipped levels.
     */
    [[nodiscard]] bool set_rows(std::span<ViewRow> rows, std::span<int> indices) noexcept;
    /** @return Whether the source row is an expanded branch. */
    [[nodiscard]] bool expanded(int index) const noexcept;
    /** @brief Folds or opens a visible branch. A hidden selection moves to that branch. */
    void set_expanded(int index, bool open) noexcept;
    /** @brief Right opens or enters a branch; Left closes it or goes to its parent. */
    void on_key_down(std::uint32_t code, host::Modifiers modifiers) noexcept override;

  protected:
    /** @brief Toggles a branch at its disclosure or selects the pressed row. */
    void on_content_down(base::PointI point, host::Modifiers modifiers) noexcept override;

  private:
    /** @brief Rebuilds visible indices without recursion or per-depth storage. */
    void rebuild(int selection) noexcept;
    std::span<ViewRow> nodes_;
    std::span<int> scratch_;
};

} // namespace visor::ui
