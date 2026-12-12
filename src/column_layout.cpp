// SPDX-License-Identifier: LGPL-3.0-or-later
#include "column_layout.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace turjan::detail {
namespace {
using Area=std::pair<std::size_t,std::uint8_t>;
struct Extent {Area first,last;std::map<Area,std::size_t> counts;};
// Feasibility belongs to full physical capacity, not an artificially shortened
// balancing trial. Do not relax a previously satisfiable keep or widow constraint.
std::map<ParagraphId,Extent> extents(const LayoutResult& result) {
    std::map<ParagraphId,Extent> output;
    for(std::size_t page=0;page<result.pages.size();++page) for(const auto& line:result.pages[page].lines) if(line.story==body_story && line.height>0) {
        auto& extent=output[line.paragraph];const Area area{page,line.text_column};
        if(extent.counts.empty()) extent.first=area;
        extent.last=area;
        ++extent.counts[area];
    }
    return output;
}
// A shortened final page must preserve the keeps/widows that fit at full height.
bool feasible_keeps(const LayoutResult& candidate,const std::map<ParagraphId,Extent>& baseline) {
    const auto current=extents(candidate);const auto& source=*candidate.document;
    for(const auto& [id,original]:baseline) {
        const auto& layout=find_paragraph(source,id).style.layout;const auto& now=current.at(id);
        if(layout.keep_lines && original.counts.size()==1 && now.counts.size()!=1) return false;
        if(layout.widow_control && std::all_of(original.counts.begin(),original.counts.end(),[](const auto& part) {return part.second>=2;}) &&
            std::any_of(now.counts.begin(),now.counts.end(),[](const auto& part) {return part.second<2;})) return false;
    }
    const auto& blocks=find_story(source,body_story).blocks;
    for(std::size_t n=1;n<blocks.size();++n) {
        const auto previous=blocks[n-1].id,next=blocks[n].id;
        if(find_paragraph(source,previous).style.layout.keep_with_next && baseline.contains(previous) && baseline.contains(next) &&
           baseline.at(previous).last==baseline.at(next).first && current.at(previous).last!=current.at(next).first) return false;
    }
    return true;
}
}
// A column is a physical translation of ordinary paragraph geometry, never a
// second source story. Input, selection, screen and PDF share these coordinates.
void shift_column_line(LineBox& line,double dx) {
    line.left+=dx;line.rotation.x+=dx;
    if(line.background_band) {line.background_band->left+=dx;line.background_band->right+=dx;}
    if(line.horizontal_clip) {line.horizontal_clip->left+=dx;line.horizontal_clip->right+=dx;}
    for(auto& run:line.runs) run.x+=dx;
    for(auto& caret:line.carets) caret.x+=dx;
    for(auto& cluster:line.clusters) {cluster.left+=dx;cluster.right+=dx;}
    for(auto& image:line.images) image.x+=dx;
    for(auto& rule:line.rules) rule.x+=dx;
}
// Only the final physical page is balanced. Earlier pages retain full-height
// flow; every trial uses the same canonical source and the same keep/widow rules.
LayoutResult balanced_columns(Snapshot source,const std::function<LayoutResult(std::optional<ColumnBalance>)>& pass) {
    auto best=pass({});const auto& page=source->page;const auto& columns=page.columns;
    if(columns.count==1) return best;
    const bool balance=source->final_section && source->final_section->start==SectionProperties::Start::continuous;
    const auto last=best.pages.size()-1;
    const auto baseline=extents(best);
    int low=1,high=page.height-page.margin_top-page.margin_bottom;
    if(balance && best.issues.empty()) for(int trial=0;trial<16 && low<high;++trial) {
        const auto middle=low+(high-low)/2;
        auto candidate=pass(ColumnBalance{last,double(middle)});
        if(candidate.pages.size()==best.pages.size() && candidate.issues.empty() && feasible_keeps(candidate,baseline)) {high=middle;best=std::move(candidate);}
        else low=middle+1;
    }
    best.profile+="; equal-text-columns-v1";
    if(columns.separator) {
        const auto width=(double(page.width)-page.margin_left-page.margin_right-(columns.count-1)*double(columns.gap))/columns.count;
        for(auto& output:best.pages) {
            double bottom=page.margin_top;
            for(const auto& line:output.lines) bottom=std::max(bottom,line.top+line.height);
            for(std::size_t column=1;column<columns.count && bottom>page.margin_top;++column) {
                const auto x=page.margin_left+column*width+(column-.5)*columns.gap;
                output.borders.push_back({x,double(page.margin_top),x,bottom,{BorderLine::solid,15,automatic_color}});
            }
        }
    }
    return best;
}
}
