// SPDX-License-Identifier: LGPL-3.0-or-later
#include "layout_patch.h"
#include "page_stories.h"
#include "table_pagination.h"
#include "layout_flow.h"
#include "document_index.h"
#include <algorithm>
#include <cmath>

namespace turjan::detail {
// Page coordinates depend on generated fields, wrapping objects and balanced
// columns. Keep those on the full paginator until their dependencies are tracked.
std::shared_ptr<const ParagraphLocations> paragraph_locations(const LayoutResult& result) {
    const auto& state=*result.document;
    for(const auto& table:state.tables) if(table.properties.placement) return {};
    if(!result.issues.empty() || !state.fields.empty() || !state.lists.empty() || state.mirror_margins || state.page.columns.count!=1) return {};
    for(const auto& object:state.objects) if(object.kind!=AnchoredKind::image || !object.inline_reference) return {};
    for(const auto& p:state.paragraphs) if(p->section_end) return {};
    auto output=std::make_shared<ParagraphLocations>();output->flow=result.flow;
    for(std::size_t page=0;page<result.pages.size();++page) {
        const auto& lines=result.pages[page].lines;
        for(std::size_t n=0;n<lines.size();++n) {
            const auto& line=lines[n];const auto kind=find_story(state,line.story).kind;
            if(kind!=StoryKind::body && kind!=StoryKind::table_cell) continue;
            auto& locations=output->paragraphs[line.paragraph];
            if(!locations.empty() && locations.back().page==page && locations.back().first+locations.back().count==n) ++locations.back().count;
            else locations.push_back({page,n,1});
        }
    }
    return output;
}

// Natural measurements use the same shaping primitive as cold layout. Only
// vertical placement/clips that are proven unchanged are transferred from it.
std::shared_ptr<const LayoutResult> patch_paragraph(const LayoutResult& before,Snapshot after,ParagraphId id,
    const std::vector<FontBinding>& fonts,const ParagraphLocations& locations) {
    const auto found=locations.paragraphs.find(id);if(found==locations.paragraphs.end()) return {};
    const auto& owner=find_story(*after,paragraph_story(*after,id));
    // Body checkpoints remain current even after bounded reflow changed page
    // membership. Secondary stories use the original index only while current.
    std::vector<std::size_t> pages;
    if(before.flow && owner.kind==StoryKind::body) {
        const auto* index=document_index(*after);if(!index) return {};
        const auto block=index->blocks.at(id);const auto& points=before.flow->points;
        for(auto page=points[block].page;page<=points[block+1].page && page<before.pages.size();++page) pages.push_back(page);
    } else {
        if(before.flow!=locations.flow) return {};
        for(const auto& segment:found->second) if(pages.empty() || pages.back()!=segment.page) pages.push_back(segment.page);
    }
    std::vector<ParagraphLocations::Segment> segments;
    for(auto page:pages) {
        const auto& source=before.pages[page].lines;
        for(std::size_t n=0;n<source.size();++n) if(source[n].paragraph==id) {
            if(!segments.empty() && segments.back().page==page && segments.back().first+segments.back().count==n) ++segments.back().count;
            else segments.push_back({page,n,1});
        }
    }
    if(segments.empty()) return {};
    const auto& old=find_paragraph(*before.document,id);const auto& paragraph=find_paragraph(*after,id);
    if(old.style!=paragraph.style || old.list || old.section_end || old.text.size()>16384 || paragraph.text.size()>16384 ||
       old.text.find_first_of("\f")!=std::string::npos || paragraph.text.find_first_of("\f")!=std::string::npos ||
       old.text.find(note_reference_character)!=std::string::npos || paragraph.text.find(note_reference_character)!=std::string::npos) return {};
    double origin=after->page.margin_left,width=double(after->page.width)-after->page.margin_left-after->page.margin_right;
    const CellOptions* cell=nullptr;
    if(owner.kind==StoryKind::table_cell) {
        if(owner.text_direction!=CellTextDirection::horizontal || owner.cell_options.fit_text) return {};
        const auto& page=before.pages[segments.front().page];
        const auto box=std::find_if(page.cells.begin(),page.cells.end(),[&](const auto& value) {return value.story==owner.id;});
        if(box==page.cells.end()) return {};
        const auto padding=cell_margins(find_table(*after,owner.owner),owner);
        origin=box->left+padding.left;width=box->width-padding.left-padding.right;cell=&owner.cell_options;
    }
    std::vector<LayoutIssue> issues;
    auto lines=paragraph_lines(paragraph,fonts,before.options,origin,width,issues,{},cell);
    if(!issues.empty()) return {};
    std::size_t count=0;
    for(const auto& segment:segments) count+=segment.count;
    bool same_flow=lines.size()==count;
    std::size_t next=0;
    for(const auto& segment:segments) for(std::size_t n=0;n<segment.count;++n) {
        const auto& previous=before.pages[segment.page].lines[segment.first+n];
        if(previous.repeated || previous.rotation.direction!=CellTextDirection::horizontal || previous.page_break_after) return {};
        if(next>=lines.size() || previous.height!=lines[next].height || std::abs(previous.baseline-previous.top-lines[next].baseline+lines[next].top)>.000001) same_flow=false;
        ++next;
    }
    std::shared_ptr<LayoutResult> output;
    if(!same_flow) {
        if(owner.kind!=StoryKind::body) return {};
        return reflow_inline(before,std::move(after),id,fonts);
    } else {
    next=0;
    for(const auto& segment:segments) for(std::size_t n=0;n<segment.count;++n) {
        const auto& previous=before.pages[segment.page].lines[segment.first+n];auto& line=lines[next++];
        if(previous.repeated || previous.rotation.direction!=CellTextDirection::horizontal || previous.page_break_after ||
           previous.height!=line.height || std::abs(previous.baseline-previous.top-line.baseline+line.top)>.000001) return {};
        line.top=previous.top;line.baseline=previous.baseline;line.story=previous.story;line.text_column=previous.text_column;
        line.vertical_clip=previous.vertical_clip;line.horizontal_clip=previous.horizontal_clip;line.clip_to_line=previous.clip_to_line;
        line.rotation=previous.rotation;
    }
    output=std::make_shared<LayoutResult>(before);output->document=std::move(after);next=0;
    for(const auto& segment:segments) for(std::size_t n=0;n<segment.count;++n)
        output->pages[segment.page].lines[segment.first+n]=std::move(lines[next++]);
    }
    const std::string flag="; character-spans-v1";
    if(old.characters.empty()!=paragraph.characters.empty()) {
        const bool spans=std::any_of(output->document->paragraphs.begin(),output->document->paragraphs.end(),[](const auto& p) {return !p->characters.empty();});
        const auto at=output->profile.find(flag);
        if(spans && at==std::string::npos) output->profile+=flag;
        if(!spans && at!=std::string::npos) output->profile.erase(at,flag.size());
    }
    output->measured_paragraphs=1;output->reused_paragraphs=output->document->paragraphs.size()-1;
    return output;
}
}
