// SPDX-License-Identifier: LGPL-3.0-or-later
#include "note_layout.h"

namespace turjan::detail {
// Return borrowed pixels/placement only for an explicitly owned image atom.
const AnchoredObject* NoteFlow::image_at(ParagraphId paragraph,std::size_t byte) const {
    const auto at=pictures.find(paragraph);if(at==pictures.end()) return nullptr;
    const auto image=at->second.find(byte);return image==at->second.end() ? nullptr : image->second;
}
// Reuse source-order numbering, story-local spacing and the ordinary paragraph
// flow. No projected text, synthetic paragraph IDs or persisted counters exist.
NoteFlow::NoteFlow(const DocumentState& document) : state(document),body_blocks(find_story(document,body_story).blocks.size()) {
    for(const auto& object:document.objects)
        if(!object.inline_reference || (object.kind!=AnchoredKind::image && object.kind!=AnchoredKind::endnote && object.kind!=AnchoredKind::footnote))
            throw std::invalid_argument("This layout profile requires managed notes or inline images");
    std::unordered_map<BookmarkId,Position> anchors;
    for(const auto& bookmark:document.bookmarks) anchors.emplace(bookmark.id,bookmark.range.first.position);
    for(const auto& object:document.objects) if(object.kind==AnchoredKind::image) {
        const auto at=anchors.at(object.anchor);pictures[at.paragraph].emplace(at.byte_offset,&object);
    }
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
}
