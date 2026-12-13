// SPDX-License-Identifier: LGPL-3.0-or-later
#include "frame_layout.h"
#include <algorithm>
namespace turjan::detail {
LayoutPoint frame_origin(const FrameGeometry& g,const PageSetup& page,double paragraph_top) {
    if(g.relative_to_margin) return {double(page.margin_left+g.x),double(page.margin_top+g.y)};
    return {g.relative_to_page ? double(g.x) : double(page.margin_left+g.x),g.relative_to_page ? double(g.y) : paragraph_top+g.y};
}
// A fixed margin object may exclude lines preceding its anchor paragraph on the
// same page. Its anchor occurrence therefore feeds the following full flow trial.
FramePages margin_frame_pages(const LayoutResult& result) {
    FramePages pages;const auto& state=*result.document;
    for(const auto& object:state.objects) if(object.geometry.relative_to_margin) {
        const auto anchor=std::find_if(state.bookmarks.begin(),state.bookmarks.end(),[&](const auto& b) {return b.id==object.anchor;})->range.first.position;
        if(paragraph_story(state,anchor.paragraph)!=body_story) throw std::invalid_argument("Margin frames currently require body anchors");
        const auto length=find_paragraph(state,anchor.paragraph).text.size();
        for(std::size_t page=0;page<result.pages.size() && !pages.contains(object.id);++page) for(const auto& line:result.pages[page].lines)
            if(line.story==body_story && line.paragraph==anchor.paragraph && line.first<=anchor.byte_offset &&
               (anchor.byte_offset<line.last || line.first==line.last || (anchor.byte_offset==length && line.last==length))) {pages.emplace(object.id,page);break;}
        if(!pages.contains(object.id)) throw std::invalid_argument("Margin frame anchor has no laid out source occurrence");
    }
    // A floating table retains its source block, with no second bookmark or
    // paragraph identity to repair when ordinary body editing changes neighbors.
    const auto& blocks=find_story(state,body_story).blocks;
    for(std::size_t i=0;i<blocks.size();++i) if(blocks[i].kind==BlockKind::table && find_table(state,blocks[i].id).properties.placement) {
        ParagraphId anchor=0;bool following=false;
        for(auto n=i+1;n<blocks.size();++n) if(blocks[n].kind==BlockKind::paragraph) {anchor=blocks[n].id;following=true;break;}
        if(!anchor) for(auto n=i;n>0;--n) if(blocks[n-1].kind==BlockKind::paragraph) {anchor=blocks[n-1].id;break;}
        for(std::size_t page=0;page<result.pages.size();++page) for(const auto& line:result.pages[page].lines)
            if(line.story==body_story && line.paragraph==anchor && (!following || line.first==0)) pages[blocks[i].id]=page;
        if(!pages.contains(blocks[i].id)) throw std::invalid_argument("Floating table anchor has no laid out source occurrence");
    }
    return pages;
}
}
