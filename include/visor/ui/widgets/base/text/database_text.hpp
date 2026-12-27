/**
 * @file database_text.hpp
 * @brief Internal widget text backed by an application font database.
 */

#pragma once

#include <array>
#include <optional>
#include <string_view>

#include "visor/base/geometry/point.hpp"
#include "visor/base/geometry/size.hpp"
#include "visor/base/memory/host_ptr.hpp"
#include "visor/canvas/color.hpp"
#include "visor/ui/font/font.hpp"
#include "visor/ui/layout/text_layout.hpp"
#include "visor/ui/widgets/base/text/text_content.hpp"

namespace visor::ui {
class Application;
class Label;
} // namespace visor::ui

namespace visor::ui::detail {

/** @brief Owns the text and retains its measured layout between draws. */
class DatabaseText final : public TextContent {
  public:
    /** @brief Copies the text and lays it out at the default device scale. */
    DatabaseText(const FontDatabase& database, std::string_view utf8, Font request,
                 canvas::ColorRole role) noexcept;
    /** @brief Uses application defaults and subscribes the owner to font changes. */
    DatabaseText(Label& owner, std::string_view utf8, canvas::ColorRole role) noexcept;
    /** @brief Detaches from the application before releasing the text. */
    ~DatabaseText() override;
    DatabaseText(const DatabaseText&) = delete;
    DatabaseText& operator=(const DatabaseText&) = delete;

    /** @return The owned UTF-8 text. */
    [[nodiscard]] std::string_view text() const noexcept override;
    /** @return The measured size, including any glyph overhangs. */
    [[nodiscard]] base::SizeI size() const noexcept override;
    /** @brief Paints the layout with its measured bounds at the widget's origin. */
    void draw(const Painter& painter, base::PointI origin) const noexcept override;
    /**
     * @brief Copies the new text and rebuilds its layout on success.
     * @return False if the new bytes did not fit and the host refused more storage.
     */
    bool set_text(std::string_view text) noexcept override;
    /** @return Whether a complete initial string was stored. */
    [[nodiscard]] bool valid() const noexcept override { return layout_.has_value(); }
    /** @brief Applies a font request and rebuilds the layout.
     * @return Changed after rebuilding the layout.
     */
    TextUpdate set_font(Font font) noexcept override;
    /** @brief Applies a device scale when it differs from the current one.
     * @return Changed if the scale differs, or Unchanged otherwise.
     */
    TextUpdate set_device_scale(double scale) noexcept override;

  private:
    friend class ::visor::ui::Application;
    /** @brief Removes this text from the application's update list. */
    void leave_defaults() noexcept;
    /** @brief Applies the application request and updates the owner's bounds. */
    void apply_default_font(const Font& font) noexcept;

    /** @brief Remeasures the owned text using the current font and scale. */
    void relayout() noexcept;

    const FontDatabase& fonts_;
    std::array<char, 24> inline_{};
    base::HostBuffer<char> extra_;
    std::string_view text_;
    Font font_;
    canvas::ColorRole role_;
    double device_scale_ = 1.0;
    std::optional<TextLayout> layout_;
    Label* owner_ = nullptr;
    DatabaseText* prev_ = nullptr;
    DatabaseText* next_ = nullptr;
};

} // namespace visor::ui::detail
