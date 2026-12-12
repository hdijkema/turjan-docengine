// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
#include <algorithm>
#include <unordered_map>

namespace turjan::detail {
struct ParagraphSpacing { double before=0,after=0; };
// Derive story-local spacing once, without changing authored properties. At a
// contextual boundary assign the net gap to the following paragraph; this lets
// keep/lookahead and table fragments consume exactly the same measured spacing.
inline std::vector<ParagraphSpacing> paragraph_spacings(const DocumentState& state,const Story& story) {
    std::vector<ParagraphSpacing> result(story.blocks.size());
    std::unordered_map<ParagraphId,const Paragraph*> paragraphs;
    if(story.blocks.size()>64) for(const auto& p:state.paragraphs) paragraphs.emplace(p->id,p.get());
    auto paragraph=[&](ParagraphId id)->const Paragraph& {return paragraphs.empty() ? find_paragraph(state,id) : *paragraphs.at(id);};
    auto before=[](const Paragraph& p) {return p.style.layout.auto_before ? p.style.character.size : p.style.layout.space_before;};
    auto after=[](const Paragraph& p) {return p.style.layout.auto_after ? p.style.character.size : p.style.layout.space_after;};
    for(std::size_t i=0;i<story.blocks.size();++i) {
        if(story.blocks[i].kind!=BlockKind::paragraph) continue;
        const auto& current=paragraph(story.blocks[i].id);
        result[i]={double(before(current)),double(after(current))};
        if(!i || story.blocks[i-1].kind!=BlockKind::paragraph) continue;
        const auto& previous=paragraph(story.blocks[i-1].id);
        const bool same_style=current.style_definition || previous.style_definition ?
            current.style_definition==previous.style_definition : current.style.name==previous.style.name;
        const auto& a=previous.style.layout; const auto& b=current.style.layout;
        const bool suppress_a=same_style && a.contextual_spacing;
        const bool suppress_b=same_style && b.contextual_spacing;
        // ISO 29500: subtract each enabled contribution from max(after,before),
        // then clamp at zero. One enabled side can leave a nonzero remainder.
        const std::int64_t gap=std::max(after(previous),before(current))-
            (suppress_a ? std::int64_t(after(previous)) : 0)-
            (suppress_b ? std::int64_t(before(current)) : 0);
        result[i-1].after=0; result[i].before=double(std::max<std::int64_t>(0,gap));
    }
    return result;
}
}
