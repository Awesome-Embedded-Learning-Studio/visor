/**
 * @file list_view.hpp
 * @brief Fixed-height rows over a borrowed table, shared by lists and trees.
 */

#pragma once

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/rect.hpp"
#include "visor/bindings/events/modifiers.hpp"
#include "visor/draw/mono_font.hpp"
#include "visor/ui/painter/painter.hpp"
#include "visor/ui/widgets/scroll_view/scroll_view.hpp"

#include <cstdint>
#include <span>
#include <string_view>

namespace visor::ui {

/** @brief A borrowed single-line label and optional preorder tree state. */
struct ViewRow {
    std::string_view text;
    int depth = 0;
    bool expanded = false;
};

/**
 * @brief Shared selection and rendering over the visible projection of a table.
 *
 * Public indices always refer to source rows, never screen positions. No row
 * owns a widget. Painting visits only rows intersecting the current clip.
 */
class RowView : public ScrollView {
  public:
    /** @brief Receives the selected source index, or -1 when cleared. */
    using SelectHandler = void (*)(int index, void* context) noexcept;

    /** @return The number of rows after folding, including those off screen. */
    [[nodiscard]] int visible_count() const noexcept;
    /** @return The physical height of each row, always at least one pixel. */
    [[nodiscard]] int row_height() const noexcept;
    /** @brief Changes the row pitch independently of the font scale. */
    void set_row_height(int height) noexcept;
    /** @return The source index at a canvas position, or -1 outside the rows. */
    [[nodiscard]] int row_at(base::PointI at) const noexcept;
    /** @return The selected source index or -1 for no selection. */
    [[nodiscard]] int selected() const noexcept { return selected_; }
    /** @brief Reveals a visible source row. -1 clears; hidden or invalid indices do nothing. */
    void select(int index) noexcept;
    /** @brief Reports changes after the new projection, selection and offset agree. */
    void set_on_change(SelectHandler handler, void* context = nullptr) noexcept;
    /** @return True so Up and Down can navigate the visible rows. */
    [[nodiscard]] bool focusable() const noexcept override { return true; }
    /** @brief Selects the previous or next visible row. */
    void on_key_down(std::uint32_t code, host::Modifiers modifiers) noexcept override;

  protected:
    /** @brief Borrows the font and initializes an empty projection. */
    RowView(base::RectI bounds, const draw::MonoFont& font, int row_height, int scale) noexcept;
    /** @brief Installs a flat source or a sorted set of visible source indices. */
    void project(std::span<const ViewRow> rows, std::span<const int> indices,
                 int selection) noexcept;
    /** @return The visible position of a source index, or -1 if absent. */
    [[nodiscard]] int position_of(int index) const noexcept;
    /** @return A source index by visible position, or -1 outside the table. */
    [[nodiscard]] int source_at(int position) const noexcept;
    /** @return Whether the source row has an immediate child. */
    [[nodiscard]] bool is_branch(int index) const noexcept;
    /** @return The horizontal range of a tree disclosure control in a local row. */
    [[nodiscard]] base::RectI disclosure(int index) const noexcept;
    /** @brief Selects a row using the same document coordinates as painting. */
    void on_content_down(base::PointI point, host::Modifiers modifiers) noexcept override;
    /** @brief Paints the rows intersecting the visible document window. */
    void draw_content(const Painter& painter) const noexcept override;
    /** @brief Keeps the selected row visible when a layout shrinks the window. */
    void on_bounds_changed() noexcept override;
    /** @return One visible row per wheel detent. */
    [[nodiscard]] int wheel_step() const noexcept override { return row_height(); }

  private:
    using ScrollView::set_content_height;
    /** @brief Draws one row, clipping text and disclosure to that row. */
    void draw_row(const Painter& painter, int index, base::RectI area) const noexcept;
    /** @brief Recomputes the document height and reconciles the selection. */
    void reflow(int selection) noexcept;

    const draw::MonoFont* font_;
    std::span<const ViewRow> rows_;
    std::span<const int> indices_;
    int pitch_;
    int selected_ = -1;
    SelectHandler changed_ = nullptr;
    void* context_ = nullptr;
};

/** @brief A flat view. Depth and expansion fields never affect this view. */
class ListView final : public RowView {
  public:
    /** @brief Borrows the font; row height is in pixels and scale controls the text. */
    ListView(base::RectI bounds, const draw::MonoFont& font, int row_height,
             int scale = 1) noexcept;
    /** @brief Borrows the rows and text until replaced. Rebind after external edits. */
    void set_rows(std::span<const ViewRow> rows) noexcept;
};

} // namespace visor::ui
