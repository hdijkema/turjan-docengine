// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/text_editor.h"
#include "turjan/notes.h"
#include "document_index.h"
#include <algorithm>
#include <utf8proc.h>

namespace turjan {
namespace {
// A cell may start with a nested table; a text caret needs a direct paragraph.
ParagraphId cell_paragraph(const DocumentState& state,StoryId cell) {
    for(const auto& block:find_story(state,cell).blocks) if(block.kind==BlockKind::paragraph) return block.id;
    throw std::invalid_argument("Cell has no direct paragraph");
}
struct OrderedRange { Position first, last; std::size_t begin, end; StoryId story; };

// Resolve story order before editing. Reject intervening tables without flattening
// their content; the registry order is not document order.
OrderedRange ordered(const DocumentState& state, TextRange range, bool graphemes = true) {
    const auto owner = paragraph_story(state, range.first.position.paragraph);
    if (owner != paragraph_story(state, range.last.position.paragraph)) throw std::invalid_argument("Text selection cannot cross stories/cells");
    const auto& story = find_story(state, owner);
    if (story.kind != StoryKind::body && story.kind != StoryKind::table_cell && story.kind != StoryKind::endnote && story.kind != StoryKind::footnote && story.kind != StoryKind::header && story.kind != StoryKind::footer && story.kind != StoryKind::text_box) throw std::invalid_argument("Unsupported editor story");
    const auto& blocks = story.blocks;
    auto index = [&](Position at) {
        if(const auto* index=detail::document_index(state)) return index->blocks.at(at.paragraph);
        for (std::size_t i = 0; i < blocks.size(); ++i)
            if (blocks[i] == Block{BlockKind::paragraph, at.paragraph}) return i;
        throw std::invalid_argument("Text editing requires paragraph endpoints in one story");
    };
    auto first = range.first.position, last = range.last.position;
    auto begin = index(first), end = index(last);
    if (begin > end || (begin == end && first.byte_offset > last.byte_offset)) {
        std::swap(first, last); std::swap(begin, end);
    }
    for (const auto at : {first, last}) {
        const auto& text = find_paragraph(state, at.paragraph).text;
        if (at.byte_offset > text.size() || (at.byte_offset < text.size() &&
            (static_cast<unsigned char>(text[at.byte_offset]) & 0xC0) == 0x80))
            throw std::invalid_argument("Text endpoint splits UTF-8");
        if (graphemes) {
            const auto boundaries = editing_boundaries(state,at.paragraph);
            if (!std::binary_search(boundaries.begin(), boundaries.end(), at.byte_offset))
                throw std::invalid_argument("Text endpoint splits a grapheme");
        }
    }
    for (auto i = begin; i <= end; ++i)
        if (blocks[i].kind != BlockKind::paragraph) throw std::invalid_argument("Text edit cannot cross a table");
    return {first, last, begin, end, owner};
}

// Logical horizontal movement treats a paragraph boundary as one navigation step.
Position adjacent(const DocumentState& state, Position at, int direction) {
    const auto range = ordered(state, {{at}, {at}}, false);
    const auto& blocks = find_story(state, range.story).blocks;
    const auto boundaries = editing_boundaries(state,at.paragraph);
    if (direction < 0) {
        auto i = std::lower_bound(boundaries.begin(), boundaries.end(), at.byte_offset);
        if (i != boundaries.begin()) return {at.paragraph, *std::prev(i)};
        if (range.begin && blocks[range.begin - 1].kind == BlockKind::paragraph) {
            const auto& p = find_paragraph(state, blocks[range.begin - 1].id);
            return {p.id, p.text.size()};
        }
    } else {
        auto i = std::upper_bound(boundaries.begin(), boundaries.end(), at.byte_offset);
        if (i != boundaries.end()) return {at.paragraph, *i};
        if (range.begin + 1 < blocks.size() && blocks[range.begin + 1].kind == BlockKind::paragraph)
            return {blocks[range.begin + 1].id, 0};
    }
    return at;
}
bool same(Position a, Position b) { return a.paragraph == b.paragraph && a.byte_offset == b.byte_offset; }

enum class TokenKind { space, word, punctuation };

// Classify grapheme heads with the core's pinned Unicode data, not the process
// locale or byte-oriented isalnum. Full graphemes remain indivisible navigation units.
std::vector<TokenKind> token_kinds(std::string_view text, const std::vector<std::size_t>& boundaries) {
    std::vector<TokenKind> result;
    for (std::size_t i = 0; i + 1 < boundaries.size(); ++i) {
        utf8proc_int32_t scalar = 0;
        const auto at = boundaries[i];
        if (utf8proc_iterate(reinterpret_cast<const utf8proc_uint8_t*>(text.data() + at),
            static_cast<utf8proc_ssize_t>(text.size() - at), &scalar) <= 0) throw std::logic_error("Invalid canonical UTF-8");
        auto kind = TokenKind::punctuation;
        switch (utf8proc_category(scalar)) {
        case UTF8PROC_CATEGORY_LU: case UTF8PROC_CATEGORY_LL: case UTF8PROC_CATEGORY_LT:
        case UTF8PROC_CATEGORY_LM: case UTF8PROC_CATEGORY_LO:
        case UTF8PROC_CATEGORY_MN: case UTF8PROC_CATEGORY_MC: case UTF8PROC_CATEGORY_ME:
        case UTF8PROC_CATEGORY_ND: case UTF8PROC_CATEGORY_NL: case UTF8PROC_CATEGORY_NO:
        case UTF8PROC_CATEGORY_PC: kind = TokenKind::word; break;
        case UTF8PROC_CATEGORY_ZS: case UTF8PROC_CATEGORY_ZL: case UTF8PROC_CATEGORY_ZP:
            kind = TokenKind::space; break;
        default:
            if (scalar >= 9 && scalar <= 13) kind = TokenKind::space;
        }
        result.push_back(kind);
    }
    for (std::size_t i = 1; i + 1 < result.size(); ++i) {
        const auto cluster = text.substr(boundaries[i], boundaries[i + 1] - boundaries[i]);
        if ((cluster == "'" || cluster == "\xE2\x80\x99") &&
            result[i - 1] == TokenKind::word && result[i + 1] == TokenKind::word) result[i] = TokenKind::word;
    }
    return result;
}

// Move to the next token start, or the previous token start after skipping space.
// Paragraph separators act as space; unsupported body blocks are hard barriers.
Position word_position(const DocumentState& state, Position at, int direction, bool cross_paragraphs = true) {
    const auto range = ordered(state, {{at}, {at}});
    const auto& blocks = find_story(state, range.story).blocks;
    auto block = range.begin;
    bool consume = true;
    for (;;) {
        const auto& text = find_paragraph(state, at.paragraph).text;
        const auto boundaries = editing_boundaries(state,at.paragraph);
        const auto kinds = token_kinds(text, boundaries);
        auto i = static_cast<std::size_t>(std::lower_bound(boundaries.begin(), boundaries.end(), at.byte_offset) - boundaries.begin());
        if (direction > 0) {
            if (consume && i < kinds.size() && kinds[i] != TokenKind::space) {
                const auto kind = kinds[i];
                while (i < kinds.size() && kinds[i] == kind) ++i;
            }
            while (i < kinds.size() && kinds[i] == TokenKind::space) ++i;
            if (i < kinds.size()) return {at.paragraph, boundaries[i]};
            if (!cross_paragraphs || block + 1 == blocks.size() || blocks[block + 1].kind != BlockKind::paragraph)
                return {at.paragraph, text.size()};
            at = {blocks[++block].id, 0};
            consume = false;
        } else {
            while (i && kinds[i - 1] == TokenKind::space) --i;
            if (i) {
                const auto kind = kinds[i - 1];
                while (i && kinds[i - 1] == kind) --i;
                return {at.paragraph, boundaries[i]};
            }
            if (!cross_paragraphs || !block || blocks[block - 1].kind != BlockKind::paragraph) return {at.paragraph, 0};
            const auto& previous = find_paragraph(state, blocks[--block].id);
            at = {previous.id, previous.text.size()};
        }
    }
}
}

// Each view registers its own live caret over the shared document authority.
TextEditor::TextEditor(std::shared_ptr<Document> document)
    : document_(std::move(document)), selected_([&] {
        if (!document_) throw std::invalid_argument("Text editor requires a document");
        const auto& blocks = find_story(*document_->snapshot(), body_story).blocks;
        for (const auto& block : blocks)
            if (block.kind == BlockKind::paragraph) return document_->track({{{block.id, 0}}, {{block.id, 0}}});
        throw std::invalid_argument("Body needs a paragraph");
    }()) {}
TextRange TextEditor::selection() const {
    if(block_selection()) return {blocks_->first.value().first,blocks_->last.value().first};
    return selected_.value();
}
void TextEditor::break_group() noexcept { group_ = 0; composition_bytes_ = 0; }
void TextEditor::select(TextRange range) {
    if(select_blocks(range)) return;
    (void)ordered(*document_->snapshot(), range);
    selected_ = document_->track(range);
    clear_table_selection();
    blocks_.reset();
    typing_style_.reset();
    break_group();
}

// Selection replacement inherits its first character; caret insertion inherits
// preceding text (or following/default at start), unless the user chose typing style.
CharacterStyle TextEditor::insertion_style() const {
    const auto state = document_->snapshot();
    Position first;
    bool caret=false;
    if(block_selection()) {
        const auto id=selected_paragraphs().front();
        first={id,selected_interval(id).first};
    } else {
        const auto range=ordered(*state,selection(),false);
        first=range.first;
        caret=same(range.first,range.last);
    }
    if (caret && typing_style_) return *typing_style_;
    const auto at = first.byte_offset;
    const auto& p=find_paragraph(*state,first.paragraph);
    auto before=at;
    while(before>=note_reference_character.size() &&
        std::string_view(p.text).substr(before-note_reference_character.size(),note_reference_character.size())==note_reference_character &&
        note_reference_at(*state,{p.id,before-note_reference_character.size()})) before-=note_reference_character.size();
    if(before!=at || note_reference_at(*state,{p.id,at})) {
        if(before) return character_style_at(p,before-1);
        auto after=at;
        while(note_reference_at(*state,{p.id,after})) after+=note_reference_character.size();
        return after<p.text.size() ? character_style_at(p,after) : p.style.character;
    }
    return character_style_at(p,caret && at ? at-1 : at);
}

// Aggregate effective spans, not just paragraph defaults. A caret reports pending
// typing attributes without manufacturing an authored revision for a UI toggle.
CharacterFormatState TextEditor::character_format() const {
    const auto state = document_->snapshot();
    CharacterFormatState result;
    bool first = true;
    auto include = [&](const CharacterStyle& style) {
        auto common = [&](auto& value, const auto& next) {
            if (first) value = next;
            else if (value && *value != next) value.reset();
        };
        common(result.family, style.family); common(result.size, style.size);
        common(result.bold, style.bold); common(result.italic, style.italic);
        common(result.underline,style.underline); common(result.strike,style.strike);
        common(result.color,style.color); common(result.highlight,style.highlight);
        common(result.script,style.script);
        common(result.underline_color,style.underline_color);
        common(result.shadow,style.shadow); common(result.outline,style.outline);
        common(result.emboss,style.emboss); common(result.engrave,style.engrave);
        common(result.small_caps,style.small_caps); common(result.all_caps,style.all_caps); common(result.hidden,style.hidden);
        common(result.scale_percent,style.scale_percent); common(result.tracking,style.tracking);
        common(result.baseline_raise,style.baseline_raise); common(result.kerning,style.kerning);
        common(result.kerning_minimum,style.kerning_minimum);
        common(result.ligatures,style.ligatures);
        first = false;
    };
    if(block_selection() || table_selection()) {
        for(auto id:selected_paragraphs()) {
            const auto& p=find_paragraph(*state,id);
            const auto [begin,end]=selected_interval(id);
            if(p.text.empty()) include(p.style.character);
            else for(const auto& span:character_spans(p)) if(span.first<end && span.last>begin) include(span.style);
        }
        return result;
    }
    const auto range = ordered(*state, selection(), false);
    if (same(range.first, range.last)) { include(insertion_style()); return result; }
    const auto& blocks = find_story(*state, range.story).blocks;
    for (auto i = range.begin; i <= range.end; ++i) {
        const auto& p = find_paragraph(*state, blocks[i].id);
        const auto begin = i == range.begin ? range.first.byte_offset : 0;
        const auto end = i == range.end ? range.last.byte_offset : p.text.size();
        for (const auto& span : character_spans(p)) if (span.first < end && span.last > begin) include(span.style);
    }
    if (first) include(insertion_style());
    return result;
}

// One transaction covers every selected paragraph/cell interval. Validate the
// whole range before changing either authored state or local typing attributes.
void TextEditor::format_characters(const CharacterFormatPatch& patch) {
    const auto state = document_->snapshot();
    break_group();
    if(block_selection() || table_selection()) {
        const auto paragraphs=selected_paragraphs();
        document_->edit("Cell character formatting",[&](Edit& edit) {
            for(auto id:paragraphs) {
                const auto& p=find_paragraph(*state,id);
                const auto [begin,end]=selected_interval(id);
                if(p.text.empty()) { auto style=p.style; style.character=apply_character_patch(style.character,patch); style.character_origin=StyleOrigin::direct; edit.set_style(id,style); }
                else edit.format_characters(id,begin,end,patch);
            }
        });
        typing_style_.reset(); return;
    }
    const auto range = ordered(*state,selection());
    if (same(range.first, range.last)) { typing_style_ = apply_character_patch(insertion_style(), patch); return; }
    const auto& blocks = find_story(*state, range.story).blocks;
    document_->edit("Character formatting", [&](Edit& edit) {
        for (auto i = range.begin; i <= range.end; ++i) {
            const auto& p = find_paragraph(*state, blocks[i].id);
            edit.format_characters(p.id, i == range.begin ? range.first.byte_offset : 0,
                i == range.end ? range.last.byte_offset : p.text.size(), patch);
        }
    });
    typing_style_.reset();
}

// Clearing direct formatting keeps named/paragraph appearance and all text.
// Different paragraph bases are resolved separately inside one atomic command.
void TextEditor::clear_character_formatting() {
    const auto state = document_->snapshot();
    break_group();
    if(block_selection() || table_selection()) {
        const auto paragraphs=selected_paragraphs();
        document_->edit("Clear selected character formatting",[&](Edit& edit) {
            for(auto id:paragraphs) {
                if(!block_selection()) edit.clear_character_styles(id);
                else { const auto [begin,end]=selected_interval(id); edit.format_characters(id,begin,end,character_patch(find_paragraph(*state,id).style.character)); }
            }
        });
        typing_style_.reset(); return;
    }
    const auto range = ordered(*state,selection());
    if (same(range.first,range.last)) {
        typing_style_ = find_paragraph(*state,range.first.paragraph).style.character;
        return;
    }
    const auto& blocks = find_story(*state,range.story).blocks;
    document_->edit("Clear character formatting",[&](Edit& edit) {
        for (auto i = range.begin; i <= range.end; ++i) {
            const auto& p = find_paragraph(*state,blocks[i].id);
            edit.format_characters(p.id,i == range.begin ? range.first.byte_offset : 0,
                i == range.end ? range.last.byte_offset : p.text.size(),character_patch(p.style.character));
        }
    });
    typing_style_.reset();
}

// A case change is a text transformation, not deletion/insertion. Canonical
// scalar maps retain internal bookmarks/fields and the same tracked selection.
void TextEditor::change_case(CaseChange change) {
    if (change != CaseChange::upper && change != CaseChange::lower && change != CaseChange::toggle)
        throw std::invalid_argument("Unknown case conversion");
    const auto state = document_->snapshot();
    if(block_selection() || table_selection()) {
        const auto paragraphs=selected_paragraphs(); break_group();
        document_->edit("Change text case",[&](Edit& edit) {
            for(auto id:paragraphs) { const auto [begin,end]=selected_interval(id); edit.change_case(id,begin,end,change); }
        });
        typing_style_.reset(); return;
    }
    const auto range = ordered(*state,selection());
    if (same(range.first,range.last)) return;
    break_group();
    const auto& blocks = find_story(*state,range.story).blocks;
    document_->edit("Change text case",[&](Edit& edit) {
        for (auto i = range.begin; i <= range.end; ++i) {
            const auto& p = find_paragraph(*state,blocks[i].id);
            edit.change_case(p.id,i == range.begin ? range.first.byte_offset : 0,
                i == range.end ? range.last.byte_offset : p.text.size(),change);
        }
    });
    typing_style_.reset();
}

// Keep the same LiveRange registration unless a grapheme snap is necessary.
// Retaining its identity preserves exact pre-deletion endpoints through undo.
void TextEditor::normalize_selection() {
    auto range = selection();
    bool changed = false;
    for (auto* anchor : {&range.first, &range.last}) {
        const auto boundaries = editing_boundaries(*document_->snapshot(),anchor->position.paragraph);
        const auto offset = *std::prev(std::upper_bound(boundaries.begin(), boundaries.end(), anchor->position.byte_offset));
        changed = changed || offset != anchor->position.byte_offset;
        anchor->position.byte_offset = offset;
    }
    if(changed && blocks_) {
        blocks_->first.reposition({range.first,range.first}); blocks_->last.reposition({range.last,range.last});
    } else if (changed) selected_.reposition(range);
}

// Copy is a pure projection; it never normalizes or trims authored whitespace.
std::string TextEditor::selected_text() const {
    if(block_selection()) return selected_document_text();
    if(table_selection()) return selected_table_text();
    const auto state = document_->snapshot();
    const auto range = ordered(*state, selection());
    const auto& blocks = find_story(*state, range.story).blocks;
    std::string result;
    for (auto i = range.begin; i <= range.end; ++i) {
        const auto& text = find_paragraph(*state, blocks[i].id).text;
        const auto begin = i == range.begin ? range.first.byte_offset : 0;
        const auto end = i == range.end ? range.last.byte_offset : text.size();
        if (i != range.begin) result += '\n';
        result.append(text, begin, end - begin);
    }
    return result;
}

// Delete the selected story interval and insert all replacement paragraphs in one
// transaction, preserving surviving character spans and explicit story boundaries.
void TextEditor::replace(TextRange selection, std::string_view input, bool paragraphs, bool typing) {
    const auto state = document_->snapshot();
    const auto block_range=block_selection();
    const auto endpoint=selection.first;
    const auto range = ordered(*state, block_range ? TextRange{endpoint,endpoint} : selection, false);
    auto character = insertion_style();
    std::string text;
    for (std::size_t i = 0; i < input.size(); ++i) {
        if (input[i] == '\r') { text += '\n'; if (i + 1 < input.size() && input[i + 1] == '\n') ++i; }
        else text += input[i];
    }
    (void)grapheme_boundaries(text); // Validate the entire replacement before mutation.
    const auto now = std::chrono::steady_clock::now();
    if (!typing || last_revision_ != state->revision || now - last_input_ > std::chrono::seconds(1)) group_ = 0;
    if (typing && !group_) group_ = document_->new_edit_group();
    const auto cells=selected_cell_stories();
    const auto grid=table_selection();
    if(grid || block_range) { typing=false; group_=0; }
    Position replacement_end=range.first;
    auto action = [&](Edit& edit) {
        Position at=range.first;
        if(grid) {
            edit.clear_table_cells(grid->table,cells);
            at={cell_paragraph(edit.state(),cells.front()),0};
        } else if(block_range) {
            at=replace_blocks(edit);
        } else {
            // Ordinary text remains story-local.
            const auto& blocks = find_story(*state, range.story).blocks;
            if (range.begin == range.end) edit.erase(range.first.paragraph, range.first.byte_offset, range.last.byte_offset);
            else {
                edit.erase(range.first.paragraph, range.first.byte_offset, find_paragraph(*state, range.first.paragraph).text.size());
                for (auto i = range.begin + 1; i <= range.end; ++i) {
                    const auto id = blocks[i].id;
                    edit.erase(id, 0, i == range.end ? range.last.byte_offset : find_paragraph(*state, id).text.size());
                    edit.join_paragraphs(range.first.paragraph, id);
                }
            }
        }
        std::size_t start = 0;
        for (;;) {
            const auto end = paragraphs ? text.find('\n', start) : std::string::npos;
            const auto part = std::string_view(text).substr(start, end == std::string::npos ? end : end - start);
            edit.insert(at, part);
            edit.format_characters(at.paragraph, at.byte_offset, at.byte_offset + part.size(),
                character_patch(character));
            at.byte_offset += part.size();
            if (end == std::string::npos) break;
            at = {edit.split_paragraph(at), 0};
            const auto definition = find_paragraph(edit.state(), at.paragraph).style_definition;
            const auto next = definition ? find_named_style(edit.state(), definition).next : 0;
            if (next && !find_paragraph(edit.state(),at.paragraph).list) {
                edit.apply_named_style(at.paragraph, next, false);
                if (!typing_style_) character = find_paragraph(edit.state(), at.paragraph).style.character;
            }
            if (find_paragraph(edit.state(), at.paragraph).text.empty() &&
                character != find_paragraph(edit.state(), at.paragraph).style.character) {
                auto style = find_paragraph(edit.state(), at.paragraph).style;
                style.character = character;
                style.character_origin = StyleOrigin::direct;
                edit.set_style(at.paragraph, style);
            }
            start = end + 1;
        }
        replacement_end=at;
    };
    const bool inline_only=!grid && !block_range && range.begin==range.end && text.find_first_of("\r\n\f")==std::string::npos &&
        text.find(note_reference_character)==std::string::npos && find_paragraph(*state,range.first.paragraph).text.find(note_reference_character)==std::string::npos;
    if(inline_only) document_->replace_inline(typing ? group_ : 0,range.first.paragraph,range.first.byte_offset,range.last.byte_offset,text,character);
    else if (typing) document_->edit_grouped(group_, "Typing", action);
    else { document_->edit("Replace text", action); group_ = 0; }
    if(block_range) selected_.reposition({{replacement_end},{replacement_end}});
    clear_table_selection();
    blocks_.reset();
    last_revision_ = document_->snapshot()->revision;
    last_input_ = now;
}
void TextEditor::insert(std::string_view text, bool typing) {
    normalize_selection();
    const auto range=selection();
    const auto& p=find_paragraph(*document_->snapshot(),range.first.position.paragraph);
    if((text=="\n" || text=="\r" || text=="\r\n") && p.list && p.text.empty() &&
       !block_selection() && !table_selection() && same(range.first.position,range.last.position)) {
        document_->edit("End list",[&](Edit& e) {e.set_paragraph_list(p.id,0);auto style=p.style;style.layout.left_indent=0;style.layout.first_line_indent=0;e.set_style(p.id,style);});
        break_group();return;
    }
    replace(selection(), text, true, typing && text.find_first_of("\r\n\t") == std::string_view::npos);
    composition_bytes_ = 0;
}
void TextEditor::soft_break() { normalize_selection(); replace(selection(), "\n", false, false); break_group(); }

// A deletion command preserves the live caret registration; undo restores that
// caret instead of manufacturing a newly selected deleted character.
void TextEditor::erase_backward() {
    if(block_selection() || table_selection()) { insert(""); return; }
    normalize_selection();
    auto range = selection();
    const auto& p=find_paragraph(*document_->snapshot(),range.first.position.paragraph);
    if(p.list && range.first.position.byte_offset==0 && same(range.first.position,range.last.position)) {
        document_->edit("Remove list",[&](Edit& e) {e.set_paragraph_list(p.id,0);auto style=p.style;style.layout.left_indent=0;style.layout.first_line_indent=0;e.set_style(p.id,style);});
        break_group();return;
    }
    if (same(range.first.position, range.last.position)) range.first.position = adjacent(*document_->snapshot(), range.first.position, -1);
    replace(range, "", false, false); break_group();
}
void TextEditor::erase_forward() {
    if(block_selection() || table_selection()) { insert(""); return; }
    normalize_selection();
    auto range = selection();
    if (same(range.first.position, range.last.position)) range.last.position = adjacent(*document_->snapshot(), range.last.position, 1);
    replace(range, "", false, false); break_group();
}

// Word motion may skip empty paragraphs; deletion must not silently eat them.
// Within a paragraph clamp to its edge; at that edge remove one separator only.
void TextEditor::erase_word(int direction) {
    if (direction != -1 && direction != 1) throw std::invalid_argument("Word direction must be -1 or +1");
    if(block_selection() || table_selection()) { insert(""); return; }
    normalize_selection();
    auto range = selection();
    if (same(range.first.position, range.last.position)) {
        const auto state = document_->snapshot();
        const auto at = range.last.position;
        const auto& text = find_paragraph(*state, at.paragraph).text;
        const bool edge = direction < 0 ? at.byte_offset == 0 : at.byte_offset == text.size();
        const auto next = edge ? adjacent(*state, at, direction) : word_position(*state, at, direction, false);
        if (direction < 0) range.first.position = next;
        else range.last.position = next;
    }
    break_group();
    if (!same(range.first.position, range.last.position)) replace(range, "", false, false);
}
// Collapse a selection toward motion, or extend from its retained anchor.
void TextEditor::move_horizontal(int direction, bool extend) {
    if(block_selection()) {
        if(extend) {
            const auto range=selection(); const auto at=adjacent(*document_->snapshot(),range.last.position,direction);
            select({range.first,{at}}); return;
        }
        const auto paragraphs=selected_paragraphs(); const auto id=direction<0 ? paragraphs.front() : paragraphs.back();
        const Position at{id,direction<0 ? 0 : find_paragraph(*document_->snapshot(),id).text.size()};
        select({{at},{at}}); return;
    }
    normalize_selection();
    auto range = selection();
    const auto order = ordered(*document_->snapshot(), range);
    Position at;
    if (!extend && !same(range.first.position, range.last.position)) at = direction < 0 ? order.first : order.last;
    else at = adjacent(*document_->snapshot(), range.last.position, direction);
    select({extend ? range.first : Anchor{at}, {at}});
}
// Like horizontal motion, a nonextended selection first collapses toward motion.
// Selecting the new range closes typing/composition without adding undo entries.
void TextEditor::move_word(int direction, bool extend) {
    if (direction != -1 && direction != 1) throw std::invalid_argument("Word direction must be -1 or +1");
    if(block_selection()) {
        if(extend) {
            const auto range=selection(); const auto at=word_position(*document_->snapshot(),range.last.position,direction);
            select({range.first,{at}}); return;
        }
        const auto paragraphs=selected_paragraphs(); const auto id=direction<0 ? paragraphs.front() : paragraphs.back();
        const Position at{id,direction<0 ? 0 : find_paragraph(*document_->snapshot(),id).text.size()};
        select({{at},{at}}); return;
    }
    normalize_selection();
    const auto range = selection();
    const auto state = document_->snapshot();
    const auto order = ordered(*state, range);
    const auto at = !extend && !same(range.first.position, range.last.position)
        ? (direction < 0 ? order.first : order.last) : word_position(*state, range.last.position, direction);
    select({extend ? range.first : Anchor{at}, {at}});
}
// Select the current story; text-only validation rejects intervening table blocks.
void TextEditor::select_all() {
    if(table_selection()) { select_table(TableSelectionKind::table); return; }
    const auto state = document_->snapshot();
    const auto& story=find_story(*state,paragraph_story(*state,selection().last.position.paragraph));
    const auto& blocks=story.blocks;
    if(story.kind==StoryKind::body && std::any_of(blocks.begin(),blocks.end(),[](const auto& b) { return b.kind==BlockKind::table; })) { select_document(); return; }
    if(story.kind==StoryKind::table_cell && std::any_of(blocks.begin(),blocks.end(),[](const auto& b) { return b.kind==BlockKind::table; })) { select_table(TableSelectionKind::cells); return; }
    const auto& first = find_paragraph(*state, blocks.front().id);
    const auto& last = find_paragraph(*state, blocks.back().id);
    select({{{first.id, 0}}, {{last.id, last.text.size()}}});
}

// Reuse canonical split/table/style primitives. Reposition the existing live range
// after commit, so structural undo/redo retains command-specific caret metadata.
ObjectId TextEditor::insert_table(std::size_t rows, std::size_t columns) {
    if(block_selection() || table_selection()) throw std::invalid_argument("Place a text caret before inserting a table");
    if (!rows || !columns || rows > 64 || columns > 64) throw std::invalid_argument("Table dimensions must be 1..64");
    normalize_selection();
    const auto state = document_->snapshot();
    const auto range = ordered(*state, selection());
    if (!same(range.first, range.last)) throw std::invalid_argument("Place a body or cell caret before inserting a table");
    auto ancestor = range.story;
    unsigned depth = 0;
    while (ancestor != body_story) {
        if (++depth >= 16) throw std::invalid_argument("Table nesting exceeds 16 levels");
        const auto& story = find_story(*state, ancestor);
        if (story.kind != StoryKind::table_cell) throw std::invalid_argument("Unsupported table parent story");
        for (const auto& parent : state->stories)
            if (std::find(parent.blocks.begin(), parent.blocks.end(), Block{BlockKind::table, story.owner}) != parent.blocks.end()) {
                ancestor = parent.id; break;
            }
    }
    auto style = find_paragraph(*state, range.first.paragraph).style;
    const auto character = insertion_style();
    if (style.character != character) { style.character = character; style.character_origin = StyleOrigin::direct; }
    style.layout.page_break_before = false;
    ObjectId id = 0;
    ParagraphId first = 0;
    break_group();
    document_->edit("Insert table", [&](Edit& edit) {
        edit.split_paragraph(range.first);
        id = edit.insert_table(range.story, range.begin + 1, rows, columns);
        const auto cells = find_table(edit.state(), id).cells;
        for (const auto cell : cells) {
            const auto paragraph = find_story(edit.state(), cell).blocks.front().id;
            if (!first) first = paragraph;
            const auto definition = find_paragraph(*state, range.first.paragraph).style_definition;
            if (definition) edit.apply_named_style(paragraph, definition);
            edit.set_style(paragraph, style);
        }
    });
    typing_style_.reset();
    selected_.reposition({{{first, 0}}, {{first, 0}}});
    return id;
}

// Cell movement is selection-only; leaving a table never manufactures text/rows.
bool TextEditor::move_cell(int direction) {
    if (direction != -1 && direction != 1) throw std::invalid_argument("Cell direction must be -1 or +1");
    const auto state = document_->snapshot();
    const auto& story = find_story(*state, paragraph_story(*state,selection().last.position.paragraph));
    if (story.kind != StoryKind::table_cell) return false;
    const auto& table = find_table(*state, story.owner);
    const auto index = static_cast<std::size_t>(std::find(table.cells.begin(), table.cells.end(), story.id) - table.cells.begin());
    Position target{};
    if ((direction > 0 && index + 1 < table.cells.size()) || (direction < 0 && index)) {
        const auto next = direction > 0 ? index + 1 : index - 1;
        target = {cell_paragraph(*state,table.cells[next]), 0};
    } else {
        bool found = false;
        for (const auto& parent : state->stories) {
            const auto block = std::find(parent.blocks.begin(), parent.blocks.end(), Block{BlockKind::table, table.id});
            if (block == parent.blocks.end()) continue;
            if (direction < 0 && block != parent.blocks.begin() && std::prev(block)->kind == BlockKind::paragraph) {
                const auto& paragraph = find_paragraph(*state, std::prev(block)->id);
                target = {paragraph.id, paragraph.text.size()}; found = true;
            }
            if (direction > 0 && std::next(block) != parent.blocks.end() && std::next(block)->kind == BlockKind::paragraph) {
                target = {std::next(block)->id, 0}; found = true;
            }
            break;
        }
        if (!found) return false;
    }
    select({{target}, {target}});
    return true;
}

// Canonical removal already maps ranges out of deleted child stories and stores
// their exact prior endpoints for undo; keep this editor's registration intact.
void TextEditor::remove_table() {
    const auto state = document_->snapshot();
    const auto& story = find_story(*state, paragraph_story(*state,selection().last.position.paragraph));
    if (story.kind != StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
    const auto id = story.owner;
    break_group();
    document_->edit("Remove table", [&](Edit& edit) { edit.remove_table(id); });
}

void TextEditor::insert_table_row(bool after) { insert_table_band(true, after); }
void TextEditor::insert_table_column(bool after) { insert_table_band(false, after); }

// Structural insertion preserves the original registered selection while entering
// a corresponding new cell, so exact command undo survives later UI refreshes.
void TextEditor::insert_table_band(bool row, bool after) {
    const auto state = document_->snapshot();
    const auto& story = find_story(*state, paragraph_story(*state,selection().last.position.paragraph));
    if (story.kind != StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
    const auto& table = find_table(*state, story.owner);
    const auto address=table_cell_address(table,story.id).value();
    auto r=address.row,c=address.column;
    const auto grid=table_selection();
    const auto before = grid ? (row ? grid->row : grid->column)+(after ? (row ? grid->rows : grid->columns) : 0) : (row ? r : c) + (after ? 1 : 0);
    break_group();
    document_->edit(row ? "Insert table row" : "Insert table column", [&](Edit& edit) {
        if (row) edit.insert_table_row(table.id, before); else edit.insert_table_column(table.id, before);
    });
    const auto current = document_->snapshot();
    const auto& resized = find_table(*current, table.id);
    if (row) r = before; else c = before;
    const auto paragraph = cell_paragraph(*current,table_cell_at(resized,r,c));
    typing_style_.reset();
    selected_.reposition({{{paragraph, 0}}, {{paragraph, 0}}});
    clear_table_selection();
}

void TextEditor::remove_table_row() { remove_table_band(true); }
void TextEditor::remove_table_column() { remove_table_band(false); }

// Use canonical removal maps instead of replacing the tracked selection, so
// other views and this command's undo retain their exact prior endpoints.
void TextEditor::remove_table_band(bool row) {
    if(const auto grid=table_selection()) {
        break_group();
        document_->edit(row ? "Remove selected rows" : "Remove selected columns",[&](Edit& edit) {
            const auto begin=row ? grid->row : grid->column, count=row ? grid->rows : grid->columns;
            for(auto n=count;n>0;--n) {
                if(row) edit.remove_table_row(grid->table,begin+n-1); else edit.remove_table_column(grid->table,begin+n-1);
            }
        });
        typing_style_.reset(); return;
    }
    const auto state = document_->snapshot();
    const auto& story = find_story(*state, paragraph_story(*state,selection().last.position.paragraph));
    if (story.kind != StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
    const auto& table = find_table(*state, story.owner);
    const auto address=table_cell_address(table,story.id).value();
    break_group();
    document_->edit(row ? "Remove table row" : "Remove table column", [&](Edit& edit) {
        if (row) edit.remove_table_row(table.id, address.row);
        else edit.remove_table_column(table.id, address.column);
    });
    typing_style_.reset();
}

// Platform replacement bytes may split a grapheme under construction, but never
// a UTF-8 scalar or text introduced by another view since the preceding compose.
void TextEditor::compose(std::string_view text, std::size_t erase_bytes) {
    auto range = selection();
    if (erase_bytes) {
        if (last_revision_ != document_->snapshot()->revision || !same(range.last.position, composition_end_) ||
            !same(range.first.position, range.last.position) || erase_bytes > composition_bytes_ || erase_bytes > range.last.position.byte_offset)
            throw RevisionConflict();
        range.first.position.byte_offset -= erase_bytes;
    }
    replace(range, text, false, true);
    composition_end_ = selection().last.position;
    composition_bytes_ = text.size();
}
} // namespace turjan
