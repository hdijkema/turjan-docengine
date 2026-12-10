// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/fields.h"
#include <algorithm>
#include <stdexcept>

namespace turjan {
namespace {

std::size_t paragraph_index(const Story& story, ParagraphId id) {
    for (std::size_t i = 0; i < story.blocks.size(); ++i)
        if (story.blocks[i] == Block{BlockKind::paragraph, id}) return i;
    throw std::out_of_range("Bookmark paragraph is absent");
}

// REF's first profile is plain authored text, not recursive expansion of other
// fields or formatted run copying. Direction of a saved range does not lose text.
std::string bookmark_text(const DocumentState& state, TextRange range) {
    auto first = range.first.position;
    auto last = range.last.position;
    const auto owner = paragraph_story(state, first.paragraph);
    if (owner != paragraph_story(state, last.paragraph)) throw std::invalid_argument("REF crosses stories");
    const auto& story = find_story(state, owner);
    auto i = paragraph_index(story, first.paragraph);
    auto end = paragraph_index(story, last.paragraph);
    if (i > end || (i == end && first.byte_offset > last.byte_offset)) {
        std::swap(first, last);
        std::swap(i, end);
    }
    std::string text;
    for (; i <= end; ++i) {
        if (story.blocks[i].kind != BlockKind::paragraph)
            throw std::invalid_argument("Plain REF across table blocks is not supported");
        const auto& p = find_paragraph(state, story.blocks[i].id);
        const auto from = p.id == first.paragraph ? first.byte_offset : 0;
        const auto to = p.id == last.paragraph ? last.byte_offset : p.text.size();
        if (from > to || to > p.text.size()) throw std::out_of_range("Invalid bookmark extent");
        text.append(p.text, from, to - from);
        if (i != end) text += '\n';
    }
    return text;
}

void check_occurrence(PageOccurrence occurrence, std::uint64_t count) {
    if (occurrence.physical_page == 0 || occurrence.physical_page > count)
        throw std::invalid_argument("Physical page is outside the layout");
}

// A stale/ambiguous context cannot silently generate current page numbers.
// Display numbers are deliberately independent of physical page count.
void validate_layout(const DocumentState& state, const FieldLayout& layout) {
    if (layout.revision != state.revision) throw RevisionConflict();
    if (layout.page_count == 0) throw std::invalid_argument("Layout must contain a page");
    check_occurrence(layout.occurrence, layout.page_count);
    for (std::size_t i = 0; i < layout.bookmarks.size(); ++i) {
        const auto& entry = layout.bookmarks[i];
        if (entry.bookmark == 0) throw std::invalid_argument("Invalid layout bookmark id");
        check_occurrence(entry.occurrence, layout.page_count);
        for (std::size_t j = 0; j < i; ++j)
            if (layout.bookmarks[j].bookmark == entry.bookmark)
                throw std::invalid_argument("Ambiguous bookmark page mapping");
    }
}
}

// Evaluation is a projection of immutable content and an optional layout result.
// In particular, automatic page values never create document revisions or undo.
FieldValue evaluate_field(const DocumentState& state, FieldId id, const FieldLayout* layout) {
    const auto field = std::find_if(state.fields.begin(), state.fields.end(),
                                  [&](const auto& f) { return f.id == id; });
    if (field == state.fields.end()) throw std::out_of_range("Unknown field id");
    if (layout) validate_layout(state, *layout);
    if (field->kind == FieldKind::bookmark_text || field->kind == FieldKind::bookmark_page) {
        const auto bookmark = std::find_if(state.bookmarks.begin(), state.bookmarks.end(),
                                         [&](const auto& b) { return b.id == field->target; });
        if (bookmark == state.bookmarks.end()) return {FieldStatus::missing_target, {}};
        if (field->kind == FieldKind::bookmark_text)
            return {FieldStatus::resolved, bookmark_text(state, bookmark->range)};
        if (layout) {
            for (const auto& entry : layout->bookmarks)
                if (entry.bookmark == field->target)
                    return {FieldStatus::resolved, std::to_string(entry.occurrence.display_number)};
        }
        return {FieldStatus::needs_layout, {}};
    }
    if(field->kind==FieldKind::cached) {
        if(field->property.empty()) return {FieldStatus::resolved,field->cached};
        const auto property=state.properties.find(field->property);
        return property==state.properties.end() ? FieldValue{FieldStatus::missing_target,{}} : FieldValue{FieldStatus::resolved,property->second};
    }
    if (!layout) return {FieldStatus::needs_layout, {}};
    if (field->kind == FieldKind::page)
        return {FieldStatus::resolved, std::to_string(layout->occurrence.display_number)};
    if (field->kind == FieldKind::num_pages)
        return {FieldStatus::resolved, std::to_string(layout->page_count)};
    throw std::invalid_argument("Unknown field kind");
}

} // namespace turjan
