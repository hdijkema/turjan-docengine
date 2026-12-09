// SPDX-License-Identifier: LGPL-3.0-or-later
#include "character_format_internal.h"
#include <algorithm>
#include <iterator>

namespace turjan {
namespace {
// Use the same scalar boundary profile as Edit text primitives, without normalization.
void boundary(const Paragraph& p, std::size_t at) {
    if (at > p.text.size() || (at < p.text.size() && (static_cast<unsigned char>(p.text[at]) & 0xc0) == 0x80))
        throw std::invalid_argument("Character format endpoint splits UTF-8");
}

// Omit defaults and merge equal adjacent overrides to keep edits/encoding canonical.
void append(std::vector<CharacterSpan>& spans, CharacterSpan span, const CharacterStyle& base) {
    if (span.first == span.last || span.style == base) return;
    if (!spans.empty() && spans.back().last == span.first && spans.back().style == span.style) spans.back().last = span.last;
    else spans.push_back(std::move(span));
}
}

// UTF-8/style validation is shared by direct commands and checkpoint import.
CharacterStyle apply_character_patch(CharacterStyle style, const CharacterFormatPatch& patch) {
    if (patch.family) style.family = *patch.family;
    if (patch.size) style.size = *patch.size;
    if (patch.bold) style.bold = *patch.bold;
    if (patch.italic) style.italic = *patch.italic;
    if (patch.underline) style.underline = *patch.underline;
    if (patch.strike) style.strike = *patch.strike;
    if (patch.color) style.color = *patch.color;
    if (patch.highlight) style.highlight = *patch.highlight;
    if (patch.script) style.script = *patch.script;
    if (patch.underline_color) style.underline_color = *patch.underline_color;
    if (patch.shadow) style.shadow = *patch.shadow;
    if (patch.outline) style.outline = *patch.outline;
    if (patch.emboss) style.emboss = *patch.emboss;
    if (patch.engrave) style.engrave = *patch.engrave;
    if (patch.small_caps) style.small_caps = *patch.small_caps;
    if (patch.all_caps) style.all_caps = *patch.all_caps;
    if (patch.hidden) style.hidden = *patch.hidden;
    if (patch.scale_percent) style.scale_percent = *patch.scale_percent;
    if (patch.tracking) style.tracking = *patch.tracking;
    if (patch.baseline_raise) style.baseline_raise = *patch.baseline_raise;
    if (patch.kerning) style.kerning = *patch.kerning;
    if (patch.kerning_minimum) style.kerning_minimum = *patch.kerning_minimum;
    if (patch.ligatures) style.ligatures = *patch.ligatures;
    ParagraphStyle validation;
    validation.character = style;
    validate_style(validation);
    (void)grapheme_boundaries(style.family);
    return style;
}

// Full copies are used by typing/replace commands; new paint properties must not
// disappear when an existing span is split or selected text is replaced.
CharacterFormatPatch character_patch(const CharacterStyle& style) {
    return {style.family,style.size,style.bold,style.italic,style.underline,style.strike,style.color,style.highlight,style.script,
        style.underline_color,style.shadow,style.outline,style.emboss,style.engrave,style.small_caps,style.all_caps,style.hidden,
        style.scale_percent,style.tracking,style.baseline_raise,style.kerning,style.kerning_minimum,style.ligatures};
}

// The final position resolves preceding text; internal reads may address any byte
// in a scalar/grapheme because canonical span boundaries never split UTF-8 scalars.
const CharacterStyle& character_style_at(const Paragraph& p, std::size_t offset) {
    if (offset > p.text.size()) throw std::out_of_range("Character style position exceeds paragraph");
    if (offset && offset == p.text.size()) --offset;
    const auto after = std::upper_bound(p.characters.begin(), p.characters.end(), offset,
        [](std::size_t at, const CharacterSpan& span) { return at < span.first; });
    if (after != p.characters.begin() && offset < std::prev(after)->last) return std::prev(after)->style;
    return p.style.character;
}

// Provide a complete owned projection for queries/maps, without storing default runs.
std::vector<CharacterSpan> character_spans(const Paragraph& p) {
    std::vector<CharacterSpan> result;
    std::size_t at = 0;
    for (const auto& span : p.characters) {
        if (at < span.first) result.push_back({at, span.first, p.style.character});
        result.push_back(span);
        at = span.last;
    }
    if (at < p.text.size()) result.push_back({at, p.text.size(), p.style.character});
    return result;
}

// Imported data must already be canonical; malformed overlaps/order are rejected,
// never silently sorted, clipped or discarded at a recovery boundary.
void validate_character_spans(const Paragraph& p) {
    const CharacterSpan* previous = nullptr;
    for (const auto& span : p.characters) {
        boundary(p, span.first); boundary(p, span.last);
        if (span.first >= span.last || span.style == p.style.character || (previous && (span.first < previous->last ||
            (span.first == previous->last && span.style == previous->style)))) throw std::invalid_argument("Noncanonical character spans");
        (void)apply_character_patch(span.style, {});
        previous = &span;
    }
}

namespace detail {
// Paragraph-default changes can make a formerly necessary override redundant.
std::vector<CharacterSpan> compact_characters(const std::vector<CharacterSpan>& source, const CharacterStyle& base) {
    std::vector<CharacterSpan> result;
    for (const auto& span : source) append(result, span, base);
    return result;
}

// A slice gets coordinates relative to its new text, preserving effective defaults
// even when joining a source whose paragraph default differs from the destination.
std::vector<CharacterSpan> slice_characters(const Paragraph& p, std::size_t first, std::size_t last, const CharacterStyle& base) {
    std::vector<CharacterSpan> result;
    for (auto span : character_spans(p)) {
        span.first = std::max(span.first, first); span.last = std::min(span.last, last);
        if (span.first >= span.last) continue;
        span.first -= first; span.last -= first;
        append(result, std::move(span), base);
    }
    return result;
}

// Insertion inherits the preceding scalar, or following/default style at start.
std::vector<CharacterSpan> insert_characters(const Paragraph& p, std::size_t at, std::size_t count) {
    auto result = slice_characters(p, 0, at, p.style.character);
    append(result, {at, at + count, character_style_at(p, at ? at - 1 : 0)}, p.style.character);
    for (auto span : slice_characters(p, at, p.text.size(), p.style.character)) {
        span.first += at + count; span.last += at + count;
        append(result, std::move(span), p.style.character);
    }
    return result;
}

// Keep prefix/suffix effective values and close the deleted coordinate interval.
std::vector<CharacterSpan> erase_characters(const Paragraph& p, std::size_t first, std::size_t last) {
    auto result = slice_characters(p, 0, first, p.style.character);
    for (auto span : slice_characters(p, last, p.text.size(), p.style.character)) {
        span.first += first; span.last += first;
        append(result, std::move(span), p.style.character);
    }
    return result;
}

// Preserve right-hand paragraph defaults as overrides under the left owner.
std::vector<CharacterSpan> join_characters(const Paragraph& first, const Paragraph& second) {
    auto result = first.characters;
    for (auto span : slice_characters(second, 0, second.text.size(), first.style.character)) {
        span.first += first.text.size(); span.last += first.text.size();
        append(result, std::move(span), first.style.character);
    }
    return result;
}
}

// Split only touched spans, retaining unmentioned properties. The COW replacement
// is installed after every result validates, so invalid patches publish nothing.
void Edit::format_characters(ParagraphId id, std::size_t first, std::size_t last, const CharacterFormatPatch& patch) {
    const auto i = index(id);
    const auto& source = *draft_.paragraphs[i];
    boundary(source, first); boundary(source, last);
    if (first > last) throw std::invalid_argument("Reversed character format interval");
    if (first == last) return;
    std::vector<CharacterSpan> result;
    for (const auto& span : character_spans(source)) {
        const auto a = std::max(first, span.first), b = std::min(last, span.last);
        if (a >= b) { append(result, span, source.style.character); continue; }
        append(result, {span.first, a, span.style}, source.style.character);
        append(result, {a, b, apply_character_patch(span.style, patch)}, source.style.character);
        append(result, {b, span.last, span.style}, source.style.character);
    }
    if (result == source.characters) return;
    auto p = std::make_shared<Paragraph>(source);
    p->characters = std::move(result);
    draft_.paragraphs[i] = std::move(p);
    changed_ = true;
}

// A host paragraph preset can explicitly reset direct text overrides atomically.
void Edit::clear_character_styles(ParagraphId id) {
    const auto i = index(id);
    if (draft_.paragraphs[i]->characters.empty()) return;
    auto p = std::make_shared<Paragraph>(*draft_.paragraphs[i]);
    p->characters.clear();
    draft_.paragraphs[i] = std::move(p);
    changed_ = true;
}
} // namespace turjan
