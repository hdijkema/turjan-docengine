// SPDX-License-Identifier: LGPL-3.0-or-later
#include "page_stories.h"
#include "frame_layout.h"
#include "note_layout.h"
#include "table_pagination.h"
#include <algorithm>
namespace turjan::detail {
// Header flow supplies both the body reservation and the final repeated ink.
double header_story_lines(const DocumentState& document,StoryId owner,std::vector<LineBox>& output,
    const std::vector<FontBinding>& fonts,const LayoutOptions& options,std::vector<LayoutIssue>& issues,
    std::stop_token stop,const NoteFlow* notes,const SectionProperties* section) {
    const auto& page=document.page;const auto usable=double(page.width-page.margin_left-page.margin_right);
        const auto distance=section ? section->header_distance : document.header_distance;
        if(owner==body_story) return double(distance);
        const auto& header=find_story(document,owner);
        const auto spacing=detail::paragraph_spacings(document,header);double top=distance;
        for(std::size_t i=0;i<header.blocks.size();++i) {
            const auto& block=header.blocks[i];
            if(block.kind!=BlockKind::paragraph) throw std::invalid_argument("Header tables require a later layout profile");
            const auto& p=find_paragraph(document,block.id);
            if(p.style.layout.page_break_before) throw std::invalid_argument("Header page breaks are not supported");
            top+=spacing[i].before;
            auto lines=paragraph_lines(p,fonts,options,page.margin_left,usable,issues,stop,nullptr,notes);
            for(auto& line:lines) {line.story=header.id;shift_line(line,top);top+=line.height;output.push_back(std::move(line));}
            top+=spacing[i].after;
        }
        return top;

}
// Compose page-owned stories from immutable sources only after physical pages and
// section occurrences are known. Raster/PDF and native hit geometry share output.
void append_page_stories(LayoutResult& result,const std::vector<const SectionProperties*>& page_sections,
    const std::unordered_map<ObjectId,FloatingPlacement>& float_positions,const std::vector<FontBinding>& fonts,
    NoteFlow* note_flow,std::stop_token stop) {
    const auto document=result.document;const auto& page=document->page;const auto& options=result.options;
    const auto usable=double(page.width-page.margin_left-page.margin_right);const auto* notes=note_flow;
    std::uint64_t page_number=0;
    for(std::size_t n=0;n<result.pages.size();++n) {
        auto& output=result.pages[n];const auto* section=n<page_sections.size() ? page_sections[n] : nullptr;
        const bool first=n==0 || page_sections[n-1]!=section;
        auto owner=n==0 && document->different_first_header ? document->first_header : document->header;
        const bool section_headers=section && (section->header || section->first_header || section->even_header);
        if(section_headers) {
            owner=section->even_and_odd && (n+1)%2==0 ? section->even_header : section->header;
            if(first && section->different_first_page) owner=section->first_header;
        }
        ++page_number;
        if(n<page_sections.size() && page_sections[n] && (n==0 || page_sections[n]!=page_sections[n-1]) && page_sections[n]->page_start) page_number=page_sections[n]->page_start;
        output.display_number=page_number;
        if(note_flow) note_flow->field_context(n+1,result.pages.size(),page_number);
        header_story_lines(*document,owner,output.lines,fonts,options,result.issues,stop,notes,section_headers ? section : nullptr);
        if(n<page_sections.size() && page_sections[n]) {
            const auto& footer_section=*page_sections[n];
            auto footer=footer_section.even_and_odd && (n+1)%2==0 ? footer_section.even_footer : footer_section.footer;
            if(footer_section.different_first_page && (n==0 || page_sections[n-1]!=page_sections[n])) footer=footer_section.first_footer;
            if(footer!=body_story) {
                const auto& story=find_story(*document,footer);const auto gaps=detail::paragraph_spacings(*document,story);
                std::vector<LineBox> lines;double top=0;
                for(std::size_t i=0;i<story.blocks.size();++i) {
                    if(story.blocks[i].kind!=BlockKind::paragraph) throw std::invalid_argument("Footer tables require a later profile");
                    top+=gaps[i].before;
                    auto shaped=paragraph_lines(find_paragraph(*document,story.blocks[i].id),fonts,options,page.margin_left,usable,result.issues,stop,nullptr,notes);
                    for(auto& line:shaped) {line.story=footer;shift_line(line,top);top+=line.height;lines.push_back(std::move(line));}
                    top+=gaps[i].after;
                }
                const auto offset=page.height-footer_section.footer_distance-top;
                for(auto& line:lines) {shift_line(line,offset);output.lines.push_back(std::move(line));}
            }
        }
        std::vector<const AnchoredObject*> frames;
        for(const auto& object:document->objects) if(object.kind==AnchoredKind::text_box || (object.kind==AnchoredKind::image && !object.inline_reference)) {
            const auto anchor=std::find_if(document->bookmarks.begin(),document->bookmarks.end(),[&](const auto& b) {return b.id==object.anchor;});
            const auto story=paragraph_story(*document,anchor->range.first.position.paragraph);
            if((owner!=body_story && story==owner) || (float_positions.contains(object.id) && float_positions.at(object.id).page==n)) frames.push_back(&object);
        }
        std::stable_sort(frames.begin(),frames.end(),[](auto a,auto b) {return a->geometry.z_order<b->geometry.z_order;});
        for(const auto* frame:frames) {
            const auto& g=frame->geometry;
            const auto physical=frame_origin(g,section ? section->page : page,g.relative_to_page ? 0 : float_positions.at(frame->id).top);
            const auto left=physical.x,origin=physical.y;
            if(frame->kind==AnchoredKind::image) {
                const auto anchor=std::find_if(document->bookmarks.begin(),document->bookmarks.end(),[&](const auto& b) {return b.id==frame->anchor;});
                LineBox line{};line.paragraph=anchor->range.first.position.paragraph;line.first=line.last=anchor->range.first.position.byte_offset;
                line.left=left;line.top=origin;line.width=g.width;line.height=g.height;line.baseline=origin+g.height;line.carets.push_back({line.first,left});
                line.images.push_back({frame->id,left,double(g.width),double(g.height),frame->image,g.rotation});output.lines.push_back(std::move(line));continue;
            }
            output.frames.push_back({frame->id,left,origin,double(g.width),double(g.height),g.background,g.border});
            const auto& story=find_story(*document,frame->content);const auto gaps=detail::paragraph_spacings(*document,story);double top=origin+g.inset_top;
            for(std::size_t i=0;i<story.blocks.size();++i) {
                if(story.blocks[i].kind!=BlockKind::paragraph) throw std::invalid_argument("Tables inside page frames require a later profile");
                const auto& p=find_paragraph(*document,story.blocks[i].id);top+=gaps[i].before;
                auto lines=paragraph_lines(p,fonts,options,left+g.inset_left,g.width-g.inset_left-g.inset_right,result.issues,stop,nullptr,notes);
                for(auto& line:lines) {
                    line.story=story.id;shift_line(line,top);top+=line.height;
                    line.horizontal_clip=HorizontalClip{left+g.inset_left,left+g.width-g.inset_right};
                    line.vertical_clip=VerticalClip{origin+g.inset_top,origin+g.height-g.inset_bottom};
                    output.lines.push_back(std::move(line));
                }
                top+=gaps[i].after;
            }
        }
        if(document->mirror_margins && n%2==1) {
            const auto dx=double(page.margin_right-page.margin_left);
            for(auto& line:output.lines) {
                const auto& story=find_story(*document,line.story);
                if(story.kind==StoryKind::text_box && find_object(*document,story.owner).geometry.relative_to_page) continue;
                line.left+=dx;line.rotation.x+=dx;
                if(line.background_band) {line.background_band->left+=dx;line.background_band->right+=dx;}
                if(line.horizontal_clip) {line.horizontal_clip->left+=dx;line.horizontal_clip->right+=dx;}
                for(auto& run:line.runs) run.x+=dx;
                for(auto& caret:line.carets) caret.x+=dx;
                for(auto& cluster:line.clusters) {cluster.left+=dx;cluster.right+=dx;}
                for(auto& image:line.images) image.x+=dx;
                for(auto& rule:line.rules) rule.x+=dx;
            }
            for(auto& cell:output.cells) cell.left+=dx;
            for(auto& row:output.rows) row.left+=dx;
            for(auto& edge:output.borders) {edge.x1+=dx;edge.x2+=dx;}
            for(auto& frame:output.frames) if(!find_object(*document,frame.object).geometry.relative_to_page) frame.left+=dx;
        }
    }
}
}
