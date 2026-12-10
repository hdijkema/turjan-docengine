// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/notes.h"
#include <algorithm>
#include <array>
#include <limits>
#include <unordered_map>
#include <unordered_set>
namespace turjan {
// Keep unsupported formats/ranges explicit instead of changing authored policy.
void validate_note_settings(const NoteSettings& s) {
    for(const auto& n:{s.footnotes,s.endnotes})
        if(static_cast<unsigned>(n.format)>2 || static_cast<unsigned>(n.restart)>2 || !n.start || n.start>65535)
            throw std::invalid_argument("Invalid note numbering policy");
    if(static_cast<unsigned>(s.footnote_placement)>1 || static_cast<unsigned>(s.endnote_placement)>1)
        throw std::invalid_argument("Invalid note placement policy");
}
void Edit::set_note_settings(const NoteSettings& settings) {
    validate_note_settings(settings);
    if(draft_.notes==settings) return;
    draft_.notes=settings;changed_=true;
}
// Imported markers retain their resolved run appearance independently of prose.
void Edit::set_note_marker(ObjectId id,const std::optional<NoteMarker>& marker) {
    const auto& original=find_object(draft_,id);
    if(!original.inline_reference || (original.kind!=AnchoredKind::footnote && original.kind!=AnchoredKind::endnote)) throw std::invalid_argument("Note marker requires a managed note");
    if(marker) {ParagraphStyle style;style.character=marker->style;validate_style(style);grapheme_boundaries(marker->style.family);}
    if(original.note_marker==marker) return;
    for(auto& object:draft_.objects) if(object.id==id) {object.note_marker=marker;break;}
    changed_=true;
}
// Only an owned, explicitly marked object is a note reference; literal U+FFFC
// text and historical zero-width note attachments have no inline hit.
const AnchoredObject* note_reference_at(const DocumentState& state,Position at) {
    if(at.byte_offset>find_paragraph(state,at.paragraph).text.size()) throw std::out_of_range("Note hit exceeds paragraph");
    for(const auto& b:state.bookmarks) if(b.range.first.position.paragraph==at.paragraph && b.range.first.position.byte_offset==at.byte_offset)
        for(const auto& o:state.objects) if(o.inline_reference && (o.kind==AnchoredKind::footnote || o.kind==AnchoredKind::endnote) && o.anchor==b.id) return &o;
    return nullptr;
}
// Navigation resolves canonical ownership independently of pages/fonts/zoom.
std::optional<Position> note_navigation_target(const DocumentState& state,Position at) {
    if(at.byte_offset>find_paragraph(state,at.paragraph).text.size()) throw std::out_of_range("Note navigation exceeds source text");
    const auto& owner=find_story(state,paragraph_story(state,at.paragraph));
    if(owner.kind==StoryKind::footnote || owner.kind==StoryKind::endnote) {
        const auto& note=find_object(state,owner.owner);if(!note.inline_reference) return {};
        for(const auto& anchor:state.bookmarks) if(anchor.id==note.anchor) return anchor.range.first.position;
    }
    auto* note=note_reference_at(state,at);
    if(!note && at.byte_offset>=note_reference_character.size()) note=note_reference_at(state,{at.paragraph,at.byte_offset-note_reference_character.size()});
    if(note) return Position{find_story(state,note->content).blocks.front().id,0};
    return {};
}
namespace {
// Roman labels remain derived strings; subtractive pairs do not alter source
// slots, byte offsets or the number of logical caret positions.
std::string label(std::uint64_t number,NoteNumberFormat format) {
    if(format==NoteNumberFormat::decimal) return std::to_string(number);
    if(number>1000000000) throw std::length_error("Roman note label exceeds profile");
    const std::pair<unsigned,const char*> parts[]{{1000,"M"},{900,"CM"},{500,"D"},{400,"CD"},{100,"C"},{90,"XC"},{50,"L"},{40,"XL"},{10,"X"},{9,"IX"},{5,"V"},{4,"IV"},{1,"I"}};
    std::string result;
    for(const auto& [value,text]:parts) while(number>=value) {result+=text;number-=value;}
    if(format==NoteNumberFormat::lower_roman) for(auto& c:result) c=static_cast<char>(c-'A'+'a');
    return result;
}
}
// Source order, not creation IDs or pagination, owns continuous numbering.
// Page restarts consume an explicit revision-bound primary-occurrence context.
std::vector<NoteLabel> note_labels(const DocumentState& state,const NoteLayout* layout) {
    validate_note_settings(state.notes);
    std::unordered_map<ObjectId,Position> anchors;
    for(const auto& b:state.bookmarks) anchors.emplace(b.id,b.range.first.position);
    std::unordered_map<ParagraphId,std::vector<const AnchoredObject*>> by_paragraph;
    std::unordered_set<ObjectId> managed;
    for(const auto& o:state.objects) if(o.inline_reference && (o.kind==AnchoredKind::footnote || o.kind==AnchoredKind::endnote)) {by_paragraph[anchors.at(o.anchor).paragraph].push_back(&o);managed.insert(o.id);}
    for(auto& [id,notes]:by_paragraph) std::sort(notes.begin(),notes.end(),[&](const auto* a,const auto* b) {return anchors.at(a->anchor).byte_offset<anchors.at(b->anchor).byte_offset;});
    std::unordered_map<ObjectId,std::uint64_t> pages;
    if(layout) {
        if(layout->revision!=state.revision) throw RevisionConflict();
        if(!layout->page_count) throw std::invalid_argument("Note layout requires a page");
        for(const auto& at:layout->occurrences)
            if(!managed.contains(at.note) || !at.page || at.page>layout->page_count || !pages.emplace(at.note,at.page).second)
                throw std::invalid_argument("Invalid/duplicate note layout occurrence");
    }
    std::vector<NoteLabel> result;
    std::unordered_set<ObjectId> visited;
    std::array<bool,2> complete{true,true};
    for(const auto& o:state.objects) if(o.inline_reference && (o.kind==AnchoredKind::footnote || o.kind==AnchoredKind::endnote) && !pages.contains(o.id)) complete[o.kind==AnchoredKind::endnote ? 1 : 0]=false;
    std::array<std::uint64_t,2> counts{};
    std::array<std::unordered_map<std::uint64_t,std::uint64_t>,2> page_counts;
    auto include=[&](const AnchoredObject& o,bool body) {
        const auto at=anchors.at(o.anchor);const auto kind=o.kind==AnchoredKind::endnote ? 1u : 0u;
        const auto& policy=kind ? state.notes.endnotes : state.notes.footnotes;
        NoteLabel value{o.id,o.kind,at,NoteLabelStatus::resolved,0,{},character_style_at(find_paragraph(state,at.paragraph),at.byte_offset)};
        if(!body) value.status=NoteLabelStatus::unsupported_story;
        else if(policy.restart==NoteRestart::each_page && !complete[kind]) value.status=NoteLabelStatus::needs_layout;
        else {
            auto& count=policy.restart==NoteRestart::each_page ? page_counts[kind][pages.at(o.id)] : counts[kind];
            if(count>std::numeric_limits<std::uint64_t>::max()-policy.start) throw std::overflow_error("Note counter exhausted");
            value.number=policy.start+count++;value.text=label(value.number,policy.format);
        }
        result.push_back(std::move(value));visited.insert(o.id);
    };
    std::function<void(StoryId)> visit=[&](StoryId owner) {
        for(const auto& b:find_story(state,owner).blocks) {
            if(b.kind==BlockKind::paragraph) {for(const auto* o:by_paragraph[b.id]) include(*o,true);}
            else {const auto& t=find_table(state,b.id);for(const auto& a:table_cell_extents(t)) visit(table_cell_at(t,a.row,a.column));}
        }
    };
    visit(body_story);
    for(const auto& o:state.objects) if(o.inline_reference && (o.kind==AnchoredKind::footnote || o.kind==AnchoredKind::endnote) && !visited.contains(o.id)) include(o,false);
    return result;
}
}
