// SPDX-License-Identifier: LGPL-3.0-or-later
#include "note_layout.h"
#include "turjan/fields.h"

namespace turjan::detail {
// Return borrowed pixels/placement only for an explicitly owned image atom.
const AnchoredObject* NoteFlow::image_at(ParagraphId paragraph,std::size_t byte) const {
    const auto at=pictures.find(paragraph);if(at==pictures.end()) return nullptr;
    const auto image=at->second.find(byte);return image==at->second.end() ? nullptr : image->second;
}
// Reuse source-order numbering, story-local spacing and the ordinary paragraph
// flow. No projected text, synthetic paragraph IDs or persisted counters exist.
NoteFlow::NoteFlow(const DocumentState& document) : state(document),body_blocks(find_story(document,body_story).blocks.size()) {
    const auto markers=list_labels(document);list_markers.insert(markers.begin(),markers.end());
    for(const auto& object:document.objects)
        if(!(object.kind==AnchoredKind::text_box && !object.next_frame) && !(object.kind==AnchoredKind::image && (object.image || !object.external_image.empty()) && !object.inline_reference) &&
           (!object.inline_reference || (object.kind!=AnchoredKind::image && object.kind!=AnchoredKind::math && object.kind!=AnchoredKind::endnote && object.kind!=AnchoredKind::footnote)))
            throw std::invalid_argument("This layout profile requires managed notes or inline images");
    std::unordered_map<BookmarkId,Position> anchors;
    for(const auto& bookmark:document.bookmarks) anchors.emplace(bookmark.id,bookmark.range.first.position);
    for(const auto& object:document.objects) if(object.inline_reference && (object.kind==AnchoredKind::image || object.kind==AnchoredKind::math)) {
        const auto at=anchors.at(object.anchor);pictures[at.paragraph].emplace(at.byte_offset,&object);
    }
    for(const auto& object:document.objects) if(object.kind==AnchoredKind::text_box) {
        const auto owner=paragraph_story(document,anchors.at(object.anchor).paragraph);
        if(find_story(document,owner).kind!=StoryKind::header && !(owner==body_story && !object.geometry.relative_to_page)) throw std::invalid_argument("Frame origin requires a body paragraph or header");
    }
    for(const auto& field:document.fields) {
        if(!field.inline_value) throw std::invalid_argument("Legacy field has no inline source geometry");
        if(field.kind==FieldKind::page || field.kind==FieldKind::num_pages) {
            auto owner=paragraph_story(document,field.at.position.paragraph);
            if(find_story(document,owner).kind==StoryKind::text_box) {
                const auto& frame=find_object(document,find_story(document,owner).owner);owner=paragraph_story(document,anchors.at(frame.anchor).paragraph);
            }
            if(find_story(document,owner).kind!=StoryKind::header && find_story(document,owner).kind!=StoryKind::footer) throw std::invalid_argument("Page fields in flowing body require a later fixed-point profile");
        }
    }
    field_context(1,1);
    const auto labels=note_labels(document);
    auto append=[&](const Story& story) {
        blocks.insert(blocks.end(),story.blocks.begin(),story.blocks.end());
        const auto gaps=paragraph_spacings(document,story);
        spacing.insert(spacing.end(),gaps.begin(),gaps.end());
        owners.insert(owners.end(),story.blocks.size(),story.id);
    };
    append(find_story(document,body_story));
    for(const auto& label:labels) {
        if(label.status!=NoteLabelStatus::resolved || label.reference_style.hidden)
            throw std::invalid_argument("Unresolved, secondary-story or hidden note reference requires a later layout profile");
        const auto& object=find_object(document,label.note);
        const auto& story=find_story(document,object.content);
        for(const auto& block:story.blocks)
            if(block.kind!=BlockKind::paragraph) throw std::invalid_argument("Tables inside note stories require a later layout profile");
        const auto& first=find_paragraph(document,story.blocks.front().id);
        if(first.style.character.hidden) throw std::invalid_argument("Hidden note marker requires a later layout profile");
        auto prefix=label;prefix.at={first.id,0};
        if(object.note_marker) {
            prefix.reference_style=object.note_marker->style;
            if(object.note_marker->gap) prefix.text+="\xc2\xa0";
        } else {
            prefix.text+="\xc2\xa0";
            prefix.reference_style=first.style.character;prefix.reference_style.script=ScriptPosition::superscript;
        }
        if(prefix.reference_style.hidden) throw std::invalid_argument("Hidden note marker requires a later layout profile");
        prefixes.emplace(first.id,std::move(prefix));
        references[label.at.paragraph].push_back(label);
        if(label.kind==AnchoredKind::footnote) footnotes.push_back(label);
        else append(story);
    }
}
// Restricted restarts already prove that fields, lists, notes and floating
// objects are absent. Their unchanged spacing lives in the flow checkpoint.
NoteFlow::NoteFlow(const DocumentState& document,const std::unordered_map<ParagraphId,std::unordered_map<std::size_t,const AnchoredObject*>>& images)
    : state(document),restart_budget(RestartBudget{}),body_blocks(find_story(document,body_story).blocks.size()),pictures(images) {}
// Fields borrow the atomic-marker geometry machinery without entering the note
// allocator or its source-order counters. Repeated headers get per-page values.
void NoteFlow::field_context(std::uint64_t page,std::uint64_t count,std::uint64_t display) {
    fields.clear();const FieldLayout context{state.revision,count,{page,display ? display : page},{}};
    for(const auto& field:state.fields) {
        const auto value=field.kind==FieldKind::bookmark_page ? FieldValue{FieldStatus::resolved,bookmark_fields.contains(field.id) ? bookmark_fields.at(field.id) : field.cached} : evaluate_field(state,field.id,&context);
        if(value.status!=FieldStatus::resolved) throw std::invalid_argument("Unresolved inline field value");
        const auto at=field.at.position;
        fields[at.paragraph].push_back({field.id,AnchoredKind::image,at,NoteLabelStatus::resolved,0,value.text,character_style_at(find_paragraph(state,at.paragraph),at.byte_offset)});
    }
}

}
