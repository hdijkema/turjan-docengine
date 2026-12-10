// SPDX-License-Identifier: LGPL-3.0-or-later
#include "footnote_layout.h"
#include <algorithm>
#include <numeric>

namespace turjan::detail {
namespace { constexpr double gap=240,epsilon=.001; }
// Retain measured glyphs privately; suffix heights make repeated body trials
// independent of the amount of note text waiting on later pages.
FootnoteFlow::FootnoteFlow(const NoteFlow& notes,std::vector<FootnoteText> text,std::stop_token stop,double body_top)
    : notes_(notes),text_(std::move(text)),top_(body_top),
      bottom_(notes.state.page.height-notes.state.page.margin_bottom),height_(bottom_-top_),
      width_(notes.state.page.width-notes.state.page.margin_left-notes.state.page.margin_right),stop_(stop) {
    if(height_<=gap) throw std::invalid_argument("Page leaves no footnote area");
    for(std::size_t i=0;i<text_.size();++i) {
        auto& note=text_[i];index_.emplace(note.note,i);note.remaining.resize(note.lines.size()+1);note.paragraph_end.resize(note.lines.size());
        for(auto n=note.lines.size();n-->0;) {
            const auto& line=note.lines[n];const auto cost=line.before+line.line.height+line.after;
            if(cost>height_-gap+epsilon) throw std::invalid_argument("Footnote line/spacing exceeds page area");
            note.remaining[n]=note.remaining[n+1]+cost;
            note.paragraph_end[n]=n+1==note.lines.size() || line.line.paragraph!=note.lines[n+1].line.paragraph ? n+1 : note.paragraph_end[n+1];
        }
    }
}
// A distinct first-page header may reserve a different body start. Pending note
// cursors survive, but the next page's physical capacity must be recomputed.
void FootnoteFlow::begin_page(double top) {
    if(page_.reserved || page_.minimum) throw std::logic_error("Footnote page must finish before changing header capacity");
    top_=top;height_=bottom_-top_;
    if(height_<=gap) throw std::invalid_argument("Header leaves no footnote area");
}
double FootnoteFlow::remaining(const FootnoteCursor& cursor) const {return text_[cursor.note].remaining[cursor.line];}
// Reserve feasible paragraph keeps, then widow pairs; impossible chains relax
// to the same minimum-start preference used by ordinary fresh-page flow.
double FootnoteFlow::minimum(const FootnoteCursor& cursor,double capacity) const {
    const auto& lines=text_[cursor.note].lines;auto at=cursor.line;
    double chain=0,first=0;
    while(at<lines.size()) {
        const auto end=text_[cursor.note].paragraph_end[at];
        const auto& style=find_paragraph(notes_.state,lines[at].line.paragraph).style.layout;
        const auto full=text_[cursor.note].remaining[at]-text_[cursor.note].remaining[end];
        double start=lines[at].before+lines[at].line.height+lines[at].after;
        if(style.widow_control && at+1<end) {
            const auto pair=start+lines[at+1].before+lines[at+1].line.height+lines[at+1].after;
            if(pair<=capacity) start=pair;
        }
        if(style.keep_lines && full<=capacity) start=full;
        if(at==cursor.line) first=start;
        if(chain+start>capacity) return first;
        if(!style.keep_with_next || end==lines.size()) return chain+start;
        if(chain+full>capacity) return first;
        chain+=full;at=end;
    }
    return first;
}
bool FootnoteFlow::references(std::span<const LineBox> lines) const {
    for(const auto& line:lines) if(const auto found=notes_.references.find(line.paragraph);found!=notes_.references.end())
        for(const auto& ref:found->second) if(ref.kind==AnchoredKind::footnote && ref.at.byte_offset>=line.first && ref.at.byte_offset<line.last) return true;
    return false;
}
// A short note stays whole when it can fit with this body unit on a fresh page.
// A long note uses remaining space, locked for this page so later body lines
// cannot squeeze an already admitted reference's note into a smaller allocation.
bool FootnoteFlow::add(FootnotePage& page,std::span<const LineBox> lines,double body_end,double unit_height) const {
    if(stop_.stop_requested()) throw LayoutCancelled{};
    std::optional<std::size_t> last_new;
    for(const auto& line:lines) if(const auto found=notes_.references.find(line.paragraph);found!=notes_.references.end())
        for(const auto& ref:found->second) if(ref.kind==AnchoredKind::footnote && ref.at.byte_offset>=line.first && ref.at.byte_offset<line.last &&
            !seen_.contains(ref.note) && std::find(page.fresh.begin(),page.fresh.end(),ref.note)==page.fresh.end()) {
            page.fresh.push_back(ref.note);page.queue.push_back({index_.at(ref.note),0});last_new=page.queue.size()-1;
        }
    if(page.queue.empty()) return body_end<=bottom_+epsilon;
    if(!last_new && page.reserved>0) return body_end<=bottom(page)+epsilon;
    const auto available=bottom_-gap-body_end;
    const auto fresh=height_-gap-unit_height;
    double total=0;for(const auto& cursor:page.queue) total+=remaining(cursor);
    double required=minimum(page.queue.front(),fresh);
    if(last_new) {
        required=0;for(std::size_t n=0;n<*last_new;++n) required+=remaining(page.queue[n]);
        required+=minimum(page.queue[*last_new],fresh);
        // Co-located references cannot move independently. If starting every
        // note cannot fit even on a fresh page, preserve source order and let
        // later notes start after the preceding long note's continuation.
        if(required>fresh+epsilon) required=minimum(page.queue.front(),fresh);
    }
    page.minimum=std::max(page.minimum,required);
    const auto desired=total<=fresh+epsilon ? total : std::min(total,available);
    page.reserved=std::max(page.reserved,desired);
    return page.minimum<=page.reserved+epsilon && page.reserved<=available+epsilon;
}
void FootnoteFlow::accept(FootnotePage page) {
    for(auto id:page.fresh) seen_.insert(id);
    page.fresh.clear();page_=std::move(page);
}
double FootnoteFlow::bottom(const FootnotePage& page) const {return page.queue.empty() ? bottom_ : bottom_-gap-page.reserved;}
bool FootnoteFlow::spills() const {
    double total=0;for(const auto& cursor:page_.queue) total+=remaining(cursor);
    return total>page_.reserved+epsilon;
}
// Finish a footer in one pass. Continued paragraphs keep their original source
// intervals; a later note cannot overtake the preceding note's remaining text.
void FootnoteFlow::finish(LayoutPage& output,double body_end) {
    if(page_.queue.empty()) return;
    const auto capacity=page_.reserved>0 ? page_.reserved : height_-gap;
    std::vector<FootnoteLine> placed;double used=0;std::size_t finished=0;
    for(auto& cursor:page_.queue) {
        const auto& lines=text_[cursor.note].lines;
        while(cursor.line<lines.size()) {
            if(stop_.stop_requested()) throw LayoutCancelled{};
            const auto need=minimum(cursor,capacity);
            if(used+need>capacity+epsilon && !placed.empty()) break;
            const auto end=text_[cursor.note].paragraph_end[cursor.line];
            auto count=std::size_t(0);double cost=0;
            while(cursor.line+count<end) {
                const auto& line=lines[cursor.line+count];const auto next=line.before+line.line.height+line.after;
                if(used+cost+next>capacity+epsilon) break;
                cost+=next;++count;
            }
            const auto& style=find_paragraph(notes_.state,lines[cursor.line].line.paragraph).style.layout;
            if(style.widow_control && cursor.line+count<end && count>2 && end-cursor.line-count==1) --count;
            if(!count) break;
            for(std::size_t n=0;n<count;++n) {placed.push_back(lines[cursor.line++]);const auto& line=placed.back();used+=line.before+line.line.height+line.after;}
            if(cursor.line<end) break;
        }
        if(cursor.line<lines.size()) break;
        ++finished;
    }
    if(placed.empty()) throw std::invalid_argument("Footnote continuation cannot make progress");
    const auto start=notes_.state.notes.footnote_placement==FootnotePlacement::page_bottom ? bottom_-used : std::min(body_end,bottom_-gap-capacity)+gap;
    double y=start;
    for(auto& item:placed) {y+=item.before;item.line.top=y;item.line.baseline+=y;y+=item.line.height+item.after;output.lines.push_back(std::move(item.line));}
    const double left=notes_.state.page.margin_left;
    output.borders.push_back({left,start-gap/2,left+std::min(2160.,width_/3),start-gap/2,{BorderLine::solid,10,0}});
    page_.queue.erase(page_.queue.begin(),page_.queue.begin()+finished);
    page_.reserved=page_.minimum=0;
}
}
