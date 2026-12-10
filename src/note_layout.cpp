// SPDX-License-Identifier: LGPL-3.0-or-later
#include "note_layout.h"

namespace turjan::detail {
// Reuse source-order numbering, story-local spacing and the ordinary paragraph
// flow. No projected text, synthetic paragraph IDs or persisted counters exist.
NoteFlow::NoteFlow(const DocumentState& document) : state(document),body_blocks(find_story(document,body_story).blocks.size()) {
    for(const auto& object:document.objects)
        if(!object.inline_reference || object.kind!=AnchoredKind::endnote)
            throw std::invalid_argument("This note layout profile requires managed endnotes only");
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
            throw std::invalid_argument("Unresolved, secondary-story or hidden endnote reference requires a later layout profile");
        const auto& object=find_object(document,label.note);
        const auto& story=find_story(document,object.content);
        for(const auto& block:story.blocks)
            if(block.kind!=BlockKind::paragraph) throw std::invalid_argument("Tables inside endnote stories require a later layout profile");
        const auto& first=find_paragraph(document,story.blocks.front().id);
        if(first.style.character.hidden) throw std::invalid_argument("Hidden endnote marker requires a later layout profile");
        auto prefix=label;prefix.at={first.id,0};prefix.text+="\xc2\xa0";
        prefix.reference_style=first.style.character;prefix.reference_style.script=ScriptPosition::superscript;
        prefixes.emplace(first.id,std::move(prefix));
        references[label.at.paragraph].push_back(label);
        append(story);
    }
}
}
