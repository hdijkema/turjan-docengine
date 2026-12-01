// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/style.h"
#include <stdexcept>

namespace turjan {

// Validate canonical dimensions without imposing screen/font availability or
// disallowing hanging indents that can legitimately extend outside the text box.
void validate_style(const ParagraphStyle& style) {
    if (style.name.empty() || style.character.family.empty() || style.character.size <= 0)
        throw std::invalid_argument("Style needs a name, font family and positive font size");
    const auto& c = style.character;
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
    if (p.space_before < 0 || p.space_after < 0 || p.left_indent < 0 || p.right_indent < 0)
        throw std::invalid_argument("Spacing and side indents must be nonnegative");
    switch (p.alignment) {
    case Alignment::left: case Alignment::center: case Alignment::right: case Alignment::justified: break;
    default: throw std::invalid_argument("Unknown paragraph alignment");
    }
    for (auto origin : {style.character_origin, style.layout_origin}) {
        if (origin != StyleOrigin::document_default && origin != StyleOrigin::named_style && origin != StyleOrigin::direct)
            throw std::invalid_argument("Unknown style provenance");
    }
    Twips previous = 0;
    for (const auto tab : p.tabs) {
        if (tab <= previous) throw std::invalid_argument("Tab stops must be positive and increasing");
        previous = tab;
    }
}

// Widen sums before comparing: malformed external values must not overflow.
void validate_page(const PageSetup& page) {
    if (page.width <= 0 || page.height <= 0 || page.margin_left < 0 || page.margin_right < 0 ||
        page.margin_top < 0 || page.margin_bottom < 0 ||
        std::int64_t(page.margin_left) + page.margin_right >= page.width ||
        std::int64_t(page.margin_top) + page.margin_bottom >= page.height)
        throw std::invalid_argument("Page must have a positive body and nonnegative margins");
}

} // namespace turjan
