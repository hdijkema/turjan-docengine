// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
#include <span>

namespace turjan {
namespace detail { struct FontFaceData; }

// Explicit design-space coordinates, copied into an owning FontFace.
struct FontVariation {
    std::uint32_t tag; // Big-endian OpenType tag (e.g. 0x77676874 for wght).
    float value;
    bool operator==(const FontVariation&) const = default;
};

// Host-selected fallback effects when a real requested face is absent. These
// immutable resource attributes are shared by shaping, ink measurement and PDF.
struct FontSynthesis {
    bool bold = false;
    bool italic = false;
    bool operator==(const FontSynthesis&) const = default;
};

// goal: Retain the exact immutable font input used by headless shaping/drawing.
// pre: bytes contain a supported OpenType face/collection; index selects a face.
// result: An owning copy, cheaply shareable across workers; invalid input throws.
//         bytes() is borrowed until the last FontFace copy dies.
// internals: Private immutable HarfBuzz face over copied bytes; each shape_run
//            creates its own mutable font/buffer. No system font substitution.
class FontFace {
public:
    explicit FontFace(std::span<const std::uint8_t> bytes, std::uint32_t index = 0);
    FontFace(std::span<const std::uint8_t> bytes, std::uint32_t index, std::span<const FontVariation> variations);
    FontFace(std::span<const std::uint8_t> bytes, std::uint32_t index,
             std::span<const FontVariation> variations, FontSynthesis synthesis);
    FontSynthesis synthesis() const noexcept;
    std::span<const FontVariation> variations() const noexcept;
    std::span<const std::uint8_t> bytes() const noexcept;
    std::uint32_t index() const noexcept;
    std::uint32_t units_per_em() const noexcept;
private:
    friend struct ShapingAccess;
    std::shared_ptr<const detail::FontFaceData> data_;
};

enum class RunDirection { left_to_right, right_to_left };
struct RunProperties {
    RunDirection direction = RunDirection::left_to_right;
    std::string script = "Latn"; // Explicit ISO 15924 tag; not guessed paragraph bidi.
    std::string language = "nl";
    bool uppercase = false; // Unicode simple display mapping; original byte clusters/text retained.
    std::int32_t scale_percent = 100;
    Twips tracking = 0;
    std::optional<bool> kerning; // Absent retains font/shaper defaults.
    bool trailing_tracking = false; // Layout supplies a following visible run on this line.
    LigatureMode ligatures=LigatureMode::font_default;
};
struct ShapedGlyph {
    std::uint32_t id;
    std::size_t cluster; // Original logical UTF-8 byte offset, even in visual RTL order.
    double advance_x;
    double advance_y;
    double offset_x;
    double offset_y;
    std::vector<double> ligature_carets; // GDEF positions relative to glyph origin.
    bool operator==(const ShapedGlyph&) const = default;
};
struct ShapedRun {
    FontFace face;
    std::string text;
    Twips size;
    RunProperties properties;
    std::vector<ShapedGlyph> glyphs; // Visual order; all measures are physical twips.
    std::vector<std::size_t> graphemes; // Logical byte boundaries; not glyph indices.
    std::vector<std::size_t> missing_clusters; // Unique logical offsets with glyph id 0.
    double ascender;
    double descender; // Normally negative; y-up font coordinates.
    double line_gap;
    double underline_position = 0, underline_thickness = 0;
    double strike_position = 0, strike_thickness = 0;
};

// goal: Shape one already itemized script/direction/font run without a GUI.
// pre: Valid paragraph UTF-8 without LF/TAB; positive size, explicit script/language.
// result: Owned glyph/cluster geometry retaining exact text and font bytes.
//         Missing coverage is reported, never silently replaced with another font.
//         Invalid arguments/font metrics throw; input/document state is unchanged.
// internals: Validate with core Unicode helpers, shape with HB native OT metrics
//            in design units, then scale to twips. No pixel size enters this path.
ShapedRun shape_run(const FontFace& face, std::string_view text, Twips size,
                    const RunProperties& properties = {});

} // namespace turjan
