// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/style.h"
#include <stdexcept>
#include <algorithm>

namespace turjan {

// Validate canonical dimensions without imposing screen/font availability or
// disallowing hanging indents that can legitimately extend outside the text box.
void validate_style(const ParagraphStyle& style) {
    if (style.name.empty() || style.character.family.empty() || style.character.size <= 0)
        throw std::invalid_argument("Style needs a name, font family and positive font size");
    const auto& c = style.character;
    if(c.ligatures>LigatureMode::font_default) throw std::invalid_argument("Unknown ligature policy");
    if(c.scale_percent<1 || c.scale_percent>1000 || c.tracking< -4000 || c.tracking>4000 ||
       c.baseline_raise< -31680 || c.baseline_raise>31680 || c.kerning_minimum<0 || c.kerning_minimum>32760)
        throw std::invalid_argument("Character scale, spacing, position or kerning threshold is out of range");
    if(c.kerning!=KerningMode::font_default && c.kerning!=KerningMode::disabled && c.kerning!=KerningMode::threshold)
        throw std::invalid_argument("Unknown kerning policy");
    if (c.underline < TextLine::none || c.underline > TextLine::double_wave ||
        (c.strike != TextLine::none && c.strike != TextLine::single && c.strike != TextLine::double_line))
        throw std::invalid_argument("Unknown text decoration");
    if ((c.emboss && c.engrave) || (c.small_caps && c.all_caps))
        throw std::invalid_argument("Conflicting text effects");
    if (c.color > automatic_color || c.highlight > automatic_color || c.underline_color > automatic_color)
        throw std::invalid_argument("Text color must be automatic or 24-bit RGB");
    if (c.script != ScriptPosition::normal && c.script != ScriptPosition::superscript && c.script != ScriptPosition::subscript)
        throw std::invalid_argument("Unknown script position");
    const auto& p = style.layout;
    if(p.background>automatic_color) throw std::invalid_argument("Paragraph background must be automatic or RGB");
    if(p.outline_level<0 || p.outline_level>9) throw std::invalid_argument("Paragraph outline level must be 0..9");
    if(p.line_spacing.value<=0 || p.line_spacing.value>32760 ||
       (p.line_spacing.rule!=LineSpacingRule::multiple && p.line_spacing.rule!=LineSpacingRule::at_least && p.line_spacing.rule!=LineSpacingRule::exact))
        throw std::invalid_argument("Invalid paragraph line spacing");
    if (p.space_before < 0 || p.space_after < 0)
        throw std::invalid_argument("Paragraph spacing must be nonnegative");
    switch (p.alignment) {
    case Alignment::left: case Alignment::center: case Alignment::right: case Alignment::justified: break;
    default: throw std::invalid_argument("Unknown paragraph alignment");
    }
    for (auto origin : {style.character_origin, style.layout_origin}) {
        if (origin != StyleOrigin::document_default && origin != StyleOrigin::named_style && origin != StyleOrigin::direct)
            throw std::invalid_argument("Unknown style provenance");
    }
    Twips previous = -1;
    for (const auto tab : p.tabs) {
        if (tab <= previous) throw std::invalid_argument("Tab stops must be positive and increasing");
        previous = tab;
    }
    previous=0;
    for(const auto& tab:p.aligned_tabs) {
        if(tab.position<=previous || static_cast<unsigned>(tab.alignment)>1 || std::find(p.tabs.begin(),p.tabs.end(),tab.position)!=p.tabs.end())
            throw std::invalid_argument("Invalid or conflicting aligned tab stop");
        previous=tab.position;
    }
}

// Widen sums before comparing: malformed external values must not overflow.
void validate_page(const PageSetup& page) {
    if (page.width <= 0 || page.height <= 0 || page.margin_left < 0 || page.margin_right < 0 ||
        page.margin_top < 0 || page.margin_bottom < 0 ||
        std::int64_t(page.margin_left) + page.margin_right >= page.width ||
        std::int64_t(page.margin_top) + page.margin_bottom >= page.height)
        throw std::invalid_argument("Page must have a positive body and nonnegative margins");
    const auto& columns=page.columns;
    const auto available=std::int64_t(page.width)-page.margin_left-page.margin_right;
    if(columns.count<1 || columns.count>12 || columns.gap<0 ||
       std::int64_t(columns.count-1)*columns.gap>=available)
        throw std::invalid_argument("Text columns require 1..12 columns and a usable nonnegative gap");
}

} // namespace turjan
