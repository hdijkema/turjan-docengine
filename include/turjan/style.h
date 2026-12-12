// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include <optional>

namespace turjan {

// Authored dimensions: 1/1440 inch, independent of screen pixels and zoom.
using Twips = std::int32_t;
enum class Alignment { left, center, right, justified };
enum class StyleOrigin { document_default, named_style, direct };

// Explicit RGB uses 0xRRGGBB; automatic means renderer ink, or no highlight.
inline constexpr std::uint32_t automatic_color = 0x1000000;
// First three values retain their checkpoint meaning. Extra patterns apply only
// to underlines; strike remains none/single/double_line.
enum class TextLine { none, single, double_line, words, thick, dotted, dotted_heavy,
    dashed, dashed_heavy, long_dash, long_dash_heavy, dash_dot, dash_dot_heavy,
    dash_dot_dot, dash_dot_dot_heavy, wave, wave_heavy, double_wave };
enum class ScriptPosition { normal, superscript, subscript };
enum class KerningMode { font_default, disabled, threshold };

// Optional OpenType categories: bitwise combinations 0..15 are valid values.
// font_default retains legacy shaper defaults (and tracking suppression), while
// none explicitly disables optional ligatures. Required script shaping survives.
enum class LigatureMode : std::uint8_t {
    none=0, standard=1, contextual=2, standard_contextual=3,
    historical=4, discretionary=8, all=15, font_default=16
};

struct CharacterStyle {
    std::string family = "Liberation Serif";
    Twips size = 220; // 11 pt. Actual font resolution belongs to layout.
    bool bold = false;
    bool italic = false;
    TextLine underline = TextLine::none;
    TextLine strike = TextLine::none;
    std::uint32_t color = automatic_color;
    std::uint32_t highlight = automatic_color;
    ScriptPosition script = ScriptPosition::normal;
    std::uint32_t underline_color = automatic_color; // Follow effective text ink.
    bool shadow = false, outline = false, emboss = false, engrave = false;
    bool small_caps = false, all_caps = false, hidden = false;
    std::int32_t scale_percent = 100; // Horizontal glyph/advance scale, 1..1000%.
    Twips tracking = 0; // Added between shaped grapheme clusters, not UTF-8 bytes.
    Twips baseline_raise = 0; // Positive raises, negative lowers; independent of script.
    KerningMode kerning = KerningMode::font_default;
    Twips kerning_minimum = 0; // Nominal font size threshold; used only by threshold.
    LigatureMode ligatures=LigatureMode::font_default;
    bool operator==(const CharacterStyle&) const = default;
};

// Direct resolved override on half-open UTF-8 byte offsets. Uncovered text uses
// ParagraphStyle::character. Canonical spans are sorted, nonoverlapping/coalesced.
struct CharacterSpan {
    std::size_t first, last;
    CharacterStyle style;
    bool operator==(const CharacterSpan&) const = default;
};
struct CharacterFormatPatch {
    std::optional<std::string> family;
    std::optional<Twips> size;
    std::optional<bool> bold, italic;
    std::optional<TextLine> underline, strike;
    std::optional<std::uint32_t> color, highlight;
    std::optional<ScriptPosition> script;
    std::optional<std::uint32_t> underline_color;
    std::optional<bool> shadow, outline, emboss, engrave, small_caps, all_caps, hidden;
    std::optional<std::int32_t> scale_percent;
    std::optional<Twips> tracking, baseline_raise;
    std::optional<KerningMode> kerning;
    std::optional<Twips> kerning_minimum;
    std::optional<LigatureMode> ligatures;
    bool operator==(const CharacterFormatPatch&) const = default;
};
// Query only: absent values mean mixed; a caret resolves all character properties.
struct CharacterFormatState {
    std::optional<std::string> family;
    std::optional<Twips> size;
    std::optional<bool> bold, italic;
    std::optional<TextLine> underline, strike;
    std::optional<std::uint32_t> color, highlight;
    std::optional<ScriptPosition> script;
    std::optional<std::uint32_t> underline_color;
    std::optional<bool> shadow, outline, emboss, engrave, small_caps, all_caps, hidden;
    std::optional<std::int32_t> scale_percent;
    std::optional<Twips> tracking, baseline_raise;
    std::optional<KerningMode> kerning;
    std::optional<Twips> kerning_minimum;
    std::optional<LigatureMode> ligatures;
};

enum class LineSpacingRule { multiple, at_least, exact };
// One inherited property: rule and amount change together. Multiples use 1/240
// of the natural line box (240=single, 360=1.5, 480=double); other rules use twips.
// Positive values through 32760 are accepted. Default retains legacy geometry.
struct LineSpacing {
    LineSpacingRule rule = LineSpacingRule::multiple;
    std::int32_t value = 240;
    bool operator==(const LineSpacing&) const = default;
};

enum class TabAlignment { center,right };
struct AlignedTab {
    Twips position;
    TabAlignment alignment;
    bool operator==(const AlignedTab&) const = default;
};
struct ParagraphLayout {
    Alignment alignment = Alignment::left;
    Twips space_before = 0;
    Twips space_after = 0;
    Twips left_indent = 0;
    Twips right_indent = 0;
    Twips first_line_indent = 0; // May be negative (hanging indent).
    std::vector<Twips> tabs; // Strictly increasing, positive, left-aligned stops.
    bool page_break_before = false;
    LineSpacing line_spacing;
    bool keep_with_next = false, keep_lines = false;
    bool widow_control = false; // Two lines at both sides of a page split, when feasible.
    std::int32_t outline_level = 9; // 0..8: heading levels 1..9; 9: body text. Semantic, not font formatting.
    // Suppress authored before/after contributions at same-style boundaries.
    // Layout derives the effective gap; stored spacing values are unchanged.
    bool contextual_spacing = false;
    std::vector<AlignedTab> aligned_tabs; // Additional center/right stops, ordered and disjoint from tabs.
    bool auto_space_dn=true; // Word East-Asian/number spacing policy; no effect without mixed scripts.
    bool baseline_alignment=false; // Explicit baseline versus automatic paragraph text alignment.
    bool suppress_auto_hyphens=false; // Authored policy retained even when automatic hyphenation is off.
    bool auto_before=false,auto_after=false; // HTML automatic spacing; explicit false overrides inheritance.
    std::uint32_t background=automatic_color; // Solid paragraph band; automatic means no fill.
    bool operator==(const ParagraphLayout&) const = default;
};

// Resolved paragraph defaults, not yet a cascading stylesheet.
// Provenance applies to each complete character/layout group, never falsely to
// individual inherited properties. Named styles are copied values in this version.
struct ParagraphStyle {
    std::string name = "Normal";
    CharacterStyle character;
    ParagraphLayout layout;
    StyleOrigin character_origin = StyleOrigin::document_default;
    StyleOrigin layout_origin = StyleOrigin::document_default;
    bool operator==(const ParagraphStyle&) const = default;
};

// Optional definition properties inherit from the base style; absent base uses
// ordinary document defaults. Direct paragraph formatting remains group-scoped.
struct ParagraphLayoutPatch {
    std::optional<Alignment> alignment;
    std::optional<Twips> space_before, space_after, left_indent, right_indent, first_line_indent;
    std::optional<std::vector<Twips>> tabs;
    std::optional<bool> page_break_before;
    std::optional<LineSpacing> line_spacing;
    std::optional<bool> keep_with_next, keep_lines, widow_control;
    std::optional<std::int32_t> outline_level; // Absent inherits; explicit 9 overrides a heading base.
    std::optional<bool> contextual_spacing; // Absent inherits; false overrides true.
    std::optional<std::vector<AlignedTab>> aligned_tabs;
    std::optional<bool> auto_space_dn,baseline_alignment;
    std::optional<bool> suppress_auto_hyphens;
    std::optional<bool> auto_before,auto_after;
    std::optional<std::uint32_t> background;
    bool operator==(const ParagraphLayoutPatch&) const = default;
};

// Equal-width text columns are section/page inputs, independent of table grids.
struct TextColumns {
    std::uint8_t count=1;
    Twips gap=720;
    bool separator=false;
    bool operator==(const TextColumns&) const = default;
};
struct PageSetup {
    Twips width = 11906; // Rounded A4 dimensions.
    Twips height = 16838;
    Twips margin_left = 1440;
    Twips margin_right = 1440;
    Twips margin_top = 1440;
    Twips margin_bottom = 1440;
    TextColumns columns;
    bool operator==(const PageSetup&) const = default;
};

// goal: Reject unusable authored style/page inputs before draft publication.
// result: No mutation; invalid_argument for empty names, invalid dimensions,
//         unordered tabs, invalid enum values or an empty page body.
// internals: validate_style checks font/layout groups; validate_page checks sums
//            in widened arithmetic. Neither resolves fonts nor computes layout.
void validate_style(const ParagraphStyle& style);
void validate_page(const PageSetup& page);

} // namespace turjan
