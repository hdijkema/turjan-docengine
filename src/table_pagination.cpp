// SPDX-License-Identifier: LGPL-3.0-or-later
#include "table_pagination.h"
#include <algorithm>
#include <cmath>

namespace turjan::detail {
namespace {
struct ParagraphFlow {
    std::size_t begin,end;
    bool keep_lines,widow_control,keep_with_next;
    double height;
};
struct CellFlow {
    LayoutCell cell;
    CellMargins margins;
    std::vector<const LineBox*> lines;
    std::vector<ParagraphFlow> paragraphs;
    std::vector<std::size_t> paragraph_index;
    std::vector<bool> linked_break; // Paragraph-link barriers, indexed by exclusive line end.
    double trailing_space=0;
    std::size_t cursor=0;
};
void cancelled(std::stop_token stop) { if(stop.stop_requested()) throw LayoutCancelled(); }
// A continuation repeats its cell margin, never the already consumed paragraph
// spacing. A new paragraph retains the measured inter-paragraph gap.
double origin(const CellFlow& cell,std::size_t cursor) {
    if(!cursor) return 0;
    const auto& line=*cell.lines[cursor]; const auto& previous=*cell.lines[cursor-1];
    const double gap=line.paragraph==previous.paragraph ? 0 : line.top-previous.top-previous.height;
    return line.top-cell.margins.top-gap;
}
// Include final paragraph spacing only on the last piece of that cell.
double extent(const CellFlow& cell,std::size_t end) {
    const auto& last=*cell.lines[end-1];
    const auto after=end==cell.lines.size() ? cell.trailing_space : 0;
    return last.top+last.height-origin(cell,cell.cursor)+cell.margins.bottom+after;
}
// Keep-lines is strong when the complete paragraph fits a fresh data body.
// Widow control avoids a single line on either side when a legal break exists.
bool legal_break(const CellFlow& cell,std::size_t end,double capacity,bool links=true) {
    if(links && cell.linked_break[end]) return false;
    if(end==cell.lines.size() || cell.lines[end]->paragraph!=cell.lines[end-1]->paragraph) return true;
    const auto& group=cell.paragraphs[cell.paragraph_index[end-1]];
    if(group.keep_lines && group.height<=capacity+.001) return false;
    if(group.widow_control && (end-std::max(group.begin,cell.cursor)<2 || group.end-end<2)) return false;
    return true;
}
// Choose a whole-line prefix. On an intrinsically too-small fresh page only,
// relax paragraph links before an impossible widow/keep preference, so
// contradictory or oversized chains cannot block progress.
std::size_t prefix(const CellFlow& cell,double available,double capacity,std::stop_token stop) {
    auto chosen=cell.cursor,unlinked=cell.cursor,fitting=cell.cursor;
    for(auto end=cell.cursor+1;end<=cell.lines.size();++end) {
        cancelled(stop);
        if(extent(cell,end)>available+.001) break;
        fitting=end;
        if(legal_break(cell,end,capacity)) chosen=end;
        if(legal_break(cell,end,capacity,false)) unlinked=end;
    }
    if(chosen==cell.cursor && available+.001>=capacity) chosen=unlinked>cell.cursor ? unlinked : fitting;
    return chosen;
}
// Keep a feasible chain through the first required lines of its terminal
// paragraph. Oversized chains instead reserve local paragraph tails with the
// next start; overlapping impossible links are relaxed only on a fresh page.
void link_paragraphs(CellFlow& cell,double capacity,std::stop_token stop) {
    const auto count=cell.paragraphs.size();
    std::vector<std::size_t> terminal(count),first_part(count);
    for(auto n=count;n>0;--n) {
        cancelled(stop); const auto index=n-1; const auto& p=cell.paragraphs[index];
        terminal[index]=p.keep_with_next && index+1<count ? terminal[index+1] : index;
        first_part[index]=p.keep_lines && p.height<=capacity+.001 ? p.end : p.begin+std::min<std::size_t>(p.end-p.begin,p.widow_control ? 2 : 1);
    }
    std::vector<int> barriers(cell.lines.size()+2,0);
    auto reserve=[&](std::size_t begin,std::size_t end) {
        const auto& last=*cell.lines[end-1];
        const double after=end==cell.lines.size() ? cell.trailing_space : 0;
        const auto height=last.top+last.height-origin(cell,begin)+cell.margins.bottom+after;
        if(height>capacity+.001 || end<=begin+1) return false;
        ++barriers[begin+1]; --barriers[end]; return true;
    };
    for(std::size_t n=0;n+1<count;++n) {
        cancelled(stop); const auto& p=cell.paragraphs[n];
        if(!p.keep_with_next) continue;
        if(reserve(p.begin,first_part[terminal[n]])) continue;
        const auto tail=p.keep_lines && p.height<=capacity+.001 ? p.begin : p.end-std::min<std::size_t>(p.end-p.begin,p.widow_control ? 2 : 1);
        (void)reserve(tail,first_part[n+1]);
    }
    // Difference counts make overlapping keep chains linear to build, including
    // a source containing thousands of linked one-line paragraphs.
    cell.linked_break.resize(cell.lines.size()+1);
    int active=0;
    for(std::size_t end=0;end<cell.linked_break.size();++end) { cancelled(stop); active+=barriers[end]; cell.linked_break[end]=active>0; }
}
// Only source-owned direct lines enter this profile. No nested rectangles or
// paragraph identities are duplicated in the canonical document.
std::vector<CellFlow> flows(const DocumentState& document,const TableRow& row,double capacity,std::stop_token stop) {
    std::vector<CellFlow> result;
    for(const auto& cell:row.cells) {
        cancelled(stop); CellFlow flow{cell,find_story(document,cell.story).margins};
        for(const auto& line:row.lines) if(line.story==cell.story) flow.lines.push_back(&line);
        if(flow.lines.empty()) throw std::invalid_argument("Table cell has no measured caret line");
        // Cache paragraph bounds once. Break testing stays constant-time even
        // when a single source paragraph spans hundreds of pages.
        for(std::size_t begin=0;begin<flow.lines.size();) {
            cancelled(stop); auto end=begin+1; while(end<flow.lines.size() && flow.lines[end]->paragraph==flow.lines[begin]->paragraph) ++end;
            const auto& style=find_paragraph(document,flow.lines[begin]->paragraph).style.layout;
            const auto height=flow.lines[end-1]->top+flow.lines[end-1]->height-flow.lines[begin]->top+flow.margins.top+flow.margins.bottom+style.space_before+style.space_after;
            flow.paragraph_index.insert(flow.paragraph_index.end(),end-begin,flow.paragraphs.size());
            flow.paragraphs.push_back({begin,end,style.keep_lines,style.widow_control,style.keep_with_next,height}); begin=end;
        }
        flow.trailing_space=find_paragraph(document,flow.lines.back()->paragraph).style.layout.space_after;
        link_paragraphs(flow,capacity,stop);
        result.push_back(std::move(flow));
    }
    return result;
}
// The maximum of independent first-cell requirements is sufficient even with
// different line heights. A universal horizontal cut is deliberately unnecessary.
double start_height(const std::vector<CellFlow>& cells,double capacity,std::stop_token stop) {
    double need=0;
    for(const auto& cell:cells) if(cell.cursor<cell.lines.size()) {
        bool found=false;
        for(auto end=cell.cursor+1;end<=cell.lines.size();++end) {
            cancelled(stop); const auto height=extent(cell,end);
            if(height>capacity+.001) break;
            if(legal_break(cell,end,capacity)) { need=std::max(need,height); found=true; break; }
        }
        if(!found) {
            const auto one=extent(cell,cell.cursor+1);
            if(one>capacity+.001) throw std::invalid_argument("A table cell line and its margins do not fit on a page");
            // Impossible widow/keep preference: reserve a fresh data body before
            // relaxing it, rather than producing a tiny partial-page fragment.
            need=capacity;
        }
    }
    return need;
}
}
// Unsupported cell flow retains the existing intact-band path; the caller must
// reject oversized bands rather than silently dropping an authored constraint.
bool can_split_row(const DocumentState& document,const Table& table,const TableRow& row,double capacity) {
    if(row.rows.size()!=1 || row.rows[0].table!=table.id || row.rows[0].row<table.header_rows) return false;
    const auto height=table_row_height(table,row.rows[0].row);
    if(!height.allow_split || height.rule==RowHeightRule::exact || height.value>capacity) return false;
    for(const auto& cell:row.cells) {
        const auto& story=find_story(document,cell.story);
        if(cell.table!=table.id || cell.rows!=1 || story.vertical_alignment!=CellVerticalAlignment::top || story.text_direction!=CellTextDirection::horizontal) return false;
        for(const auto& block:story.blocks)
            if(block.kind!=BlockKind::paragraph) return false;
    }
    return true;
}
// Header lookahead and actual row placement share the exact same first-prefix
// contract. Unsupported profiles continue to reserve their complete measured band.
double row_start_height(const DocumentState& document,const Table& table,const TableRow& row,double capacity,std::stop_token stop) {
    if(!can_split_row(document,table,row,capacity)) return row.height;
    return std::max<double>(table_row_height(table,row.rows[0].row).value,start_height(flows(document,row,capacity,stop),capacity,stop));
}
// Every nonfinal piece fills the current data body. Cell cursors advance
// independently; stable byte offsets and shaped glyph/font resources survive.
TableFragments split_row(const DocumentState& document,const Table& table,const TableRow& row,double first_capacity,double capacity,std::stop_token stop) {
    auto cells=flows(document,row,capacity,stop); TableFragments result;
    const auto minimum=table_row_height(table,row.rows[0].row).value;
    result.next_page=first_capacity+.001<std::max<double>(minimum,start_height(cells,capacity,stop));
    double available=result.next_page ? capacity : first_capacity,consumed=0;
    if(row.height<=available+.001) { result.pieces.push_back(row); return result; }
    for(;;) {
        cancelled(stop); TableRow piece; piece.rows=row.rows;
        bool remaining=false; double used=std::max(0.,minimum-consumed);
        for(auto& cell:cells) {
            auto rectangle=cell.cell; rectangle.top=0;
            if(cell.cursor==cell.lines.size()) {
                // No ink is repeated, but an empty continuation still has the
                // correct editable owner when hit near a short cell's bottom.
                auto caret=*cell.lines.back(); caret.first=caret.last;
                caret.runs.clear(); caret.clusters.clear(); caret.carets={{caret.last,caret.left}}; caret.width=0;
                const auto shift=cell.margins.top-caret.top; caret.top+=shift; caret.baseline+=shift;
                piece.lines.push_back(std::move(caret));
            } else {
                const auto end=prefix(cell,available,capacity,stop);
                if(end==cell.cursor) throw std::invalid_argument("A table cell fragment cannot make progress");
                used=std::max(used,extent(cell,end));
                const auto shift=-origin(cell,cell.cursor);
                for(auto n=cell.cursor;n<end;++n) { auto line=*cell.lines[n]; line.top+=shift; line.baseline+=shift; piece.lines.push_back(std::move(line)); }
                cell.cursor=end; remaining |= end<cell.lines.size();
            }
            piece.cells.push_back(rectangle);
        }
        piece.height=remaining ? available : used;
        for(auto& logical:piece.rows) { logical.top=0; logical.height=piece.height; logical.source_height=row.height; logical.continues_before=!result.pieces.empty(); logical.continues_after=remaining; }
        for(auto& cell:piece.cells) { cell.height=piece.height; cell.continues_before=!result.pieces.empty(); cell.continues_after=remaining; }
        consumed+=piece.height; result.pieces.push_back(std::move(piece));
        if(!remaining) return result;
        available=capacity;
    }
}
}
