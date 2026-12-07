// SPDX-License-Identifier: LGPL-3.0-or-later
#include "table_pagination.h"
#include <algorithm>
#include <cmath>

namespace turjan::detail {
// Retain the paragraph block's reference frame through nested/page translations.
void shift_line(LineBox& line,double dy) {
    line.top+=dy; line.baseline+=dy;
    if(line.rotation.direction!=CellTextDirection::horizontal) line.rotation.y+=dy;
}
namespace {
struct BlockFlow {
    std::size_t begin,end,first_data;
    bool keep_lines,widow_control,keep_with_next;
    double height,headers=0;
    bool table=false;
};
struct CellFlow {
    LayoutCell cell;
    CellMargins margins;
    const TableRow* measured;
    std::vector<const CellUnit*> units;
    std::vector<BlockFlow> blocks;
    std::vector<std::size_t> block_index;
    std::vector<bool> linked_break;
    double trailing_space=0;
    std::size_t cursor=0;
    double leading_space=0;
    CellVerticalAlignment alignment=CellVerticalAlignment::top;
};
void cancelled(std::stop_token stop) { if(stop.stop_requested()) throw LayoutCancelled(); }
// Only a continuation inside a nested table needs a copied prefix. A new child
// block uses its original prefix and cannot break before its first data band.
double repeated_height(const CellFlow& cell,std::size_t cursor) {
    const auto& group=cell.blocks[cell.block_index[cursor]];
    return group.table && cursor>=group.first_data && cursor>group.begin ? group.headers : 0;
}
// Repeat cell margins and nested headers, retaining measured gaps between blocks.
// Direct lines and nested row bands both use one source-local vertical coordinate.
double origin(const CellFlow& cell,std::size_t cursor) {
    const auto& unit=*cell.units[cursor];
    const auto gap=!cursor ? cell.leading_space : cell.block_index[cursor]==cell.block_index[cursor-1] ? 0 : unit.top-cell.units[cursor-1]->top-cell.units[cursor-1]->height;
    return unit.top-cell.margins.top-gap-repeated_height(cell,cursor);
}
// Final paragraph spacing belongs only to its final piece, not every continuation.
double extent(const CellFlow& cell,std::size_t end) {
    const auto& last=*cell.units[end-1];
    return last.top+last.height-origin(cell,cell.cursor)+cell.margins.bottom+(end==cell.units.size() ? cell.trailing_space : 0);
}
// Nested headers cannot be orphaned, including after keep preferences relax.
// Other boundaries retain the direct-paragraph keep-lines/widow policy.
bool legal_break(const CellFlow& cell,std::size_t end,double capacity,bool links=true) {
    if(links && cell.linked_break[end]) return false;
    if(end==cell.units.size() || cell.block_index[end]!=cell.block_index[end-1]) return true;
    const auto& group=cell.blocks[cell.block_index[end-1]];
    if(group.table && end<=group.first_data) return false;
    if(group.keep_lines && group.height<=capacity+.001) return false;
    if(group.widow_control && (end-std::max(group.begin,cell.cursor)<2 || group.end-end<2)) return false;
    return true;
}
// A fresh body's last fallback can relax impossible paragraph preferences, but
// never cut a nested band or separate its original header from all of its data.
bool structural_break(const CellFlow& cell,std::size_t end) {
    if(end==cell.units.size() || cell.block_index[end]!=cell.block_index[end-1]) return true;
    const auto& group=cell.blocks[cell.block_index[end-1]];
    return !group.table || end>group.first_data;
}
// Each active cell consumes its own prefix. Links relax before keep-lines/widows
// on a fresh page; an indivisible nested band never becomes a clipped slice.
std::size_t prefix(const CellFlow& cell,double available,double capacity,std::stop_token stop) {
    auto chosen=cell.cursor,unlinked=cell.cursor,fitting=cell.cursor;
    for(auto end=cell.cursor+1;end<=cell.units.size();++end) {
        cancelled(stop);
        if(extent(cell,end)>available+.001) break;
        if(structural_break(cell,end)) fitting=end;
        if(legal_break(cell,end,capacity)) chosen=end;
        if(legal_break(cell,end,capacity,false)) unlinked=end;
    }
    if(chosen==cell.cursor && available+.001>=capacity) chosen=unlinked>cell.cursor ? unlinked : fitting;
    return chosen;
}
// Build feasible keep chains or local tails with successor starts. Table starts
// reserve original headers plus a complete data band; difference counts keep
// overlapping paragraph chains linear to build.
void link_blocks(CellFlow& cell,double capacity,std::stop_token stop) {
    const auto count=cell.blocks.size();
    std::vector<std::size_t> terminal(count),first_part(count);
    for(auto n=count;n>0;--n) {
        cancelled(stop); const auto index=n-1; const auto& p=cell.blocks[index];
        terminal[index]=p.keep_with_next && index+1<count ? terminal[index+1] : index;
        first_part[index]=p.keep_lines && p.height<=capacity+.001 ? p.end : p.table ? std::min(p.end,p.first_data+1) : p.begin+std::min<std::size_t>(p.end-p.begin,p.widow_control ? 2 : 1);
    }
    std::vector<int> barriers(cell.units.size()+2,0);
    auto reserve=[&](std::size_t begin,std::size_t end) {
        const auto& last=*cell.units[end-1];
        const auto height=last.top+last.height-origin(cell,begin)+cell.margins.bottom+(end==cell.units.size() ? cell.trailing_space : 0);
        if(height>capacity+.001 || end<=begin+1) return false;
        ++barriers[begin+1]; --barriers[end]; return true;
    };
    for(std::size_t n=0;n+1<count;++n) {
        cancelled(stop); const auto& p=cell.blocks[n];
        if(!p.keep_with_next) continue;
        if(reserve(p.begin,first_part[terminal[n]])) continue;
        const auto tail=p.keep_lines && p.height<=capacity+.001 ? p.begin : p.end-std::min<std::size_t>(p.end-p.begin,p.widow_control ? 2 : 1);
        (void)reserve(tail,first_part[n+1]);
    }
    cell.linked_break.resize(cell.units.size()+1);
    int active=0;
    for(std::size_t end=0;end<cell.linked_break.size();++end) { cancelled(stop); active+=barriers[end]; cell.linked_break[end]=active>0; }
}
// Copy a measured unit into private prepared storage. Index ranges are rebuilt
// after translation; no pointer into a growing vector escapes this operation.
void append_unit(TableRow& target,CellUnit unit,const TableRow& source,double shift) {
    const auto lines=unit.lines,cells=unit.cells,rows=unit.rows;
    unit.top+=shift;
    unit.lines={target.lines.size(),lines.count}; unit.cells={target.cells.size(),cells.count}; unit.rows={target.rows.size(),rows.count};
    for(auto n=lines.first;n<lines.first+lines.count;++n) { auto line=source.lines[n]; shift_line(line,shift); target.lines.push_back(std::move(line)); }
    for(auto n=cells.first;n<cells.first+cells.count;++n) { auto cell=source.cells[n]; cell.top+=shift; target.cells.push_back(cell); }
    for(auto n=rows.first;n<rows.first+rows.count;++n) { auto row=source.rows[n]; row.top+=shift; target.rows.push_back(row); }
    target.units.push_back(std::move(unit));
}
// Lazily prepare only oversized nested bands. Ordinary leaf/intact geometry is
// borrowed unchanged. Child fragments reserve all enclosing margins and the
// child's repeated prefix before invoking this same planner recursively.
std::optional<TableRow> prepare_nested(const DocumentState& document,const Table& table,const TableRow& source,double first_capacity,double capacity,std::stop_token stop) {
    bool needed=false;
    for(const auto& cell:source.cells) if(cell.table==table.id) {
        const auto margins=cell_margins(table,find_story(document,cell.story)); ObjectId block=0; double headers=0;
        for(const auto& unit:source.units) if(unit.story==cell.story && unit.block.kind==BlockKind::table) {
            if(block!=unit.block.id) { block=unit.block.id; headers=0; }
            const auto& child=find_table(document,block);
            if(unit.row<child.header_rows) headers+=unit.height;
            else if(unit.height+headers+margins.top+margins.bottom>capacity+.001) needed=true;
        }
    }
    if(!needed) return {};
    TableRow prepared; prepared.height=source.height;
    for(const auto& row:source.rows) if(row.table==table.id) prepared.rows.push_back(row);
    for(const auto& cell:source.cells) if(cell.table==table.id) prepared.cells.push_back(cell);
    for(const auto& cell:source.cells) if(cell.table==table.id) {
        const auto& story=find_story(document,cell.story); const auto margins=cell_margins(table,story);
        ObjectId block=0; double headers=0,delta=0,first_top=0,leading=0; bool first=true;
        for(const auto& unit:source.units) if(unit.story==cell.story) {
            cancelled(stop);
            if(first) {
                first_top=unit.top; first=false;
                if(unit.block.kind==BlockKind::paragraph) leading=find_paragraph(document,unit.block.id).style.layout.space_before;
            }
            if(unit.block.kind!=BlockKind::table) { block=0; append_unit(prepared,unit,source,delta); continue; }
            if(block!=unit.block.id) { block=unit.block.id; headers=0; }
            const auto& child=find_table(document,block);
            if(unit.row<child.header_rows) { headers+=unit.height; append_unit(prepared,unit,source,delta); continue; }
            const double fresh=capacity-margins.top-margins.bottom-headers;
            if(unit.height<=fresh+.001) { append_unit(prepared,unit,source,delta); continue; }
            if(!unit.nested || fresh<=0 || !can_split_row(document,child,*unit.nested,fresh))
                throw std::invalid_argument("This table row cannot split within the supported cell flow profile");
            // Share the first fresh body with a feasible preceding parent prefix.
            // Larger prefixes have already needed pages of their own; exact
            // global/Word-optimal packing is not inferred from measured offsets.
            const double prefix=unit.top-first_top+leading+delta-headers;
            const double available=first_capacity-margins.top-margins.bottom-headers-prefix;
            const double child_first=available>0 && available<fresh ? available : fresh;
            auto fragments=split_row(document,child,*unit.nested,child_first,fresh,stop);
            double emitted=0;
            for(const auto& part:fragments.pieces) {
                CellUnit piece{unit.story,unit.block,0,part.height}; piece.row=unit.row;
                piece.lines={0,part.lines.size()}; piece.cells={0,part.cells.size()}; piece.rows={0,part.rows.size()};
                append_unit(prepared,std::move(piece),part,unit.top+delta+emitted); emitted+=part.height;
            }
            delta+=emitted-unit.height;
        }
    }
    return prepared;
}
// Borrow flat slices measured in layout.cpp. One block is a direct paragraph or
// a child table's sequence of bands/fragments; grandchildren stay inside them.
std::vector<CellFlow> flows(const DocumentState& document,const Table& table,const TableRow& row,double capacity,std::stop_token stop) {
    std::vector<CellFlow> result;
    for(const auto& cell:row.cells) if(cell.table==table.id) {
        cancelled(stop); const auto& story=find_story(document,cell.story); CellFlow flow{cell,cell_margins(table,story),&row}; flow.alignment=story.vertical_alignment;
        for(const auto& unit:row.units) if(unit.story==cell.story) flow.units.push_back(&unit);
        if(flow.units.empty()) throw std::invalid_argument("Table cell has no measured units");
        if(flow.units.front()->block.kind==BlockKind::paragraph) flow.leading_space=find_paragraph(document,flow.units.front()->block.id).style.layout.space_before;
        if(flow.units.back()->block.kind==BlockKind::paragraph) flow.trailing_space=find_paragraph(document,flow.units.back()->block.id).style.layout.space_after;
        for(std::size_t begin=0;begin<flow.units.size();) {
            cancelled(stop); auto end=begin+1; const auto block=flow.units[begin]->block;
            while(end<flow.units.size() && flow.units[end]->block.id==block.id) ++end;
            BlockFlow group{begin,end,begin,false,false,false,0};
            if(block.kind==BlockKind::paragraph) {
                const auto& style=find_paragraph(document,block.id).style.layout;
                group.keep_lines=style.keep_lines; group.keep_with_next=style.keep_with_next; group.widow_control=style.widow_control;
                group.height=flow.units[end-1]->top+flow.units[end-1]->height-flow.units[begin]->top+flow.margins.top+flow.margins.bottom+style.space_before+style.space_after;
            } else {
                const auto& child=find_table(document,block.id); group.table=true; group.keep_lines=child.properties.keep_together;
                while(group.first_data<end && flow.units[group.first_data]->row<child.header_rows) { group.headers+=flow.units[group.first_data]->height; ++group.first_data; }
                const auto gap=begin ? flow.units[begin]->top-flow.units[begin-1]->top-flow.units[begin-1]->height : flow.leading_space;
                group.height=flow.units[end-1]->top+flow.units[end-1]->height-flow.units[begin]->top+flow.margins.top+flow.margins.bottom+gap;
            }
            flow.block_index.insert(flow.block_index.end(),end-begin,flow.blocks.size()); flow.blocks.push_back(group); begin=end;
        }
        link_blocks(flow,capacity,stop); result.push_back(std::move(flow));
    }
    return result;
}
// Header/body lookahead shares these per-cell minimum requirements with actual
// placement. Impossible preferences reserve a fresh body before relaxing.
double start_height(const std::vector<CellFlow>& cells,double capacity,std::stop_token stop) {
    double need=0;
    for(const auto& cell:cells) if(cell.cursor<cell.units.size()) {
        bool found=false;
        for(auto end=cell.cursor+1;end<=cell.units.size();++end) {
            cancelled(stop); const auto height=extent(cell,end);
            if(height>capacity+.001) break;
            if(legal_break(cell,end,capacity)) { need=std::max(need,height); found=true; break; }
        }
        if(!found) {
            if(prefix(cell,capacity,capacity,stop)==cell.cursor) throw std::invalid_argument("A table cell line and its margins do not fit on a page");
            need=capacity;
        }
    }
    return need;
}
// Copy one geometry slice, including ancestor-before-child cell order. Header
// occurrences preserve source identities and are flagged, never authored copies.
void emit_unit(TableRow& piece,const CellFlow& cell,const CellUnit& unit,double shift,bool repeated) {
    const auto& source=*cell.measured;
    for(auto n=unit.rows.first;n<unit.rows.first+unit.rows.count;++n) { auto row=source.rows[n]; row.top+=shift; row.repeated|=repeated; piece.rows.push_back(row); }
    for(auto n=unit.cells.first;n<unit.cells.first+unit.cells.count;++n) { auto box=source.cells[n]; box.top+=shift; box.repeated|=repeated; piece.cells.push_back(box); }
    for(auto n=unit.lines.first;n<unit.lines.first+unit.lines.count;++n) { auto line=source.lines[n]; shift_line(line,shift); line.repeated|=repeated; piece.lines.push_back(std::move(line)); }
}
// Blank parent space must hit a direct parent paragraph, even when the visible
// piece contains only child rows. Prefer a consumed endpoint; otherwise use the
// first following direct paragraph's start. No ink or source text is duplicated.
void parent_caret(TableRow& piece,const CellFlow& cell,double top=0,double height=0) {
    const LineBox* candidate=nullptr; bool consumed=false;
    for(std::size_t n=0;n<cell.units.size();++n) if(cell.units[n]->block.kind==BlockKind::paragraph) {
        const auto& range=cell.units[n]->lines;
        if(n<cell.cursor) { candidate=&cell.measured->lines[range.first+range.count-1]; consumed=true; }
        else if(!candidate) { candidate=&cell.measured->lines[range.first]; break; }
    }
    if(!candidate) throw std::invalid_argument("Table cell has no direct caret paragraph");
    auto line=*candidate; const auto at=consumed ? line.last : line.first;
    line.first=at; line.last=at; line.runs.clear(); line.clusters.clear(); line.carets={{at,line.left}}; line.width=0;
    const auto spare=std::max(0.,height-cell.margins.top-cell.margins.bottom-line.height);
    top+=cell.alignment==CellVerticalAlignment::center ? spare/2 : cell.alignment==CellVerticalAlignment::bottom ? spare : 0;
    shift_line(line,top+cell.margins.top-line.top); piece.lines.push_back(std::move(line));
}
// Word's observed split-cell policy aligns the placed content inside each
// physical occurrence. Normalize measured whole-cell alignment in origin(), then
// translate the entire chosen flow (including child rows/headers) as one unit.
void place_cell(TableRow& piece,CellFlow& cell,LayoutCell rectangle,std::size_t chosen) {
    piece.cells.push_back(rectangle); const auto own_first=piece.lines.size();
    const bool active=chosen>cell.cursor; double offset=0;
    if(active) {
        const auto spare=std::max(0.,rectangle.height-extent(cell,chosen));
        offset=cell.alignment==CellVerticalAlignment::center ? spare/2 : cell.alignment==CellVerticalAlignment::bottom ? spare : 0;
        const auto& group=cell.blocks[cell.block_index[cell.cursor]];
        if(repeated_height(cell,cell.cursor)>0) {
            const auto shift=rectangle.top+offset+cell.margins.top-cell.units[group.begin]->top;
            for(auto n=group.begin;n<group.first_data;++n) emit_unit(piece,cell,*cell.units[n],shift,true);
        }
        const auto shift=rectangle.top+offset-origin(cell,cell.cursor);
        for(auto n=cell.cursor;n<chosen;++n) emit_unit(piece,cell,*cell.units[n],shift,false);
        cell.cursor=chosen;
    }
    if(std::none_of(piece.lines.begin()+static_cast<std::ptrdiff_t>(own_first),piece.lines.end(),[&](const auto& line) { return line.story==cell.cell.story; })) parent_caret(piece,cell,rectangle.top+offset,active ? 0 : rectangle.height);
}
// A page owns whole or partial logical rows and proposed cell cursors. Planning
// never advances source cursors. offset tracks measured row extent already placed;
// content may need additional parts after that extent because margins repeat.
struct SpanPage {
    std::vector<LayoutRow> rows;
    std::vector<std::size_t> ends;
    double height=0;
    bool complete=true;
};
// Collect only this table's logical grid; descendant rows are emitted by units.
std::vector<LayoutRow> logical_rows(const TableRow& row,ObjectId table) {
    std::vector<LayoutRow> result;
    for(const auto& item:row.rows) if(item.table==table) result.push_back(item);
    return result;
}
// Intersect a canonical owner with this page's logical row parts. This does not
// use its off-page measured y: repeated margins/tail growth change physical y.
std::pair<double,double> cell_slot(const CellFlow& cell,const std::vector<LayoutRow>& rows) {
    double top=0,height=0; bool found=false;
    for(const auto& row:rows) if(row.row>=cell.cell.row && row.row<cell.cell.row+cell.cell.rows) {
        if(!found) { top=row.top; found=true; }
        height+=row.height;
    }
    return {top,height};
}
// Evaluate one candidate page. Earlier-ending owners must fit before the last
// row; terminal tails can grow only that last row. An incomplete last row consumes
// prefixes and may continue beyond its measured extent until ending owners finish.
std::optional<SpanPage> span_page(const std::vector<CellFlow>& cells,const std::vector<LayoutRow>& source,std::size_t begin,std::size_t end,double offset,bool complete,double available,double capacity,std::stop_token stop) {
    SpanPage page; page.complete=complete; const auto first=source[begin].row,last=source[end-1].row+1;
    for(auto at=begin;at<end;++at) {
        auto row=source[at]; row.top=page.height; row.source_height=row.height;
        if(at==begin) { row.height=std::max(0.,row.height-offset); row.continues_before=offset>0; }
        if(at+1==end && !complete) row.height=available-page.height;
        if(row.height<0 || (at+1<end && row.height<=0)) return {};
        row.continues_after=at+1==end && !complete;
        page.height+=row.height; page.rows.push_back(row);
    }
    if(page.height>available+.001) return {};
    double extra=0;
    for(const auto& cell:cells) {
        cancelled(stop); const auto finish=cell.cell.row+cell.cell.rows;
        if(cell.cell.row>=last || finish<=first || cell.cursor==cell.units.size()) continue;
        const bool terminal=finish<last || (finish==last && complete);
        if(!terminal) continue;
        const auto [top,slot]=cell_slot(cell,page.rows); const auto need=extent(cell,cell.units.size());
        if(need>slot+.001) {
            if(finish!=last || !complete) return {};
            extra=std::max(extra,need-slot);
        }
    }
    if(page.height+extra>available+.001) return {};
    if(!complete || end<source.size()) extra=available-page.height;
    page.height+=extra; page.rows.back().height+=extra;
    if(page.height<=0 || page.rows.back().height<=0) return {};
    bool ending_finished=true;
    for(const auto& cell:cells) {
        cancelled(stop); const auto finish=cell.cell.row+cell.cell.rows;
        auto chosen=cell.cursor;
        if(cell.cell.row<last && finish>first && cell.cursor<cell.units.size()) {
            const auto [top,slot]=cell_slot(cell,page.rows);
            chosen=finish<last || (finish==last && complete) ? cell.units.size() : prefix(cell,slot,capacity,stop);
            if(chosen==cell.cursor) return {};
        }
        if(finish==last && chosen<cell.units.size()) ending_finished=false;
        page.ends.push_back(chosen);
    }
    // Do not create a zero-height closure on the next page when a partial plan
    // happened to finish both the source height budget and every ending owner.
    const auto remaining=source[end-1].height-(end-1==begin ? offset : 0);
    if(!complete && ending_finished && page.rows.back().height+.001>=remaining) {
        page.complete=true; page.rows.back().continues_after=false;
    }
    return page;
}
// Respect the first legal cell prefixes. A row that itself fits fresh retains its
// previous whole-row reservation; a taller row reserves only a feasible start.
double span_start(const std::vector<CellFlow>& cells,const std::vector<LayoutRow>& rows,double capacity,std::stop_token stop) {
    std::vector<CellFlow> active;
    for(const auto& cell:cells) if(cell.cell.row==rows.front().row) active.push_back(cell);
    const auto measured=rows.front().height<=capacity+.001 ? rows.front().height : 0;
    return std::max(measured,start_height(active,capacity,stop));
}
// Prefer complete rows where possible; take a partial oversized row into spare
// room before moving to a fresh body. Last-resort partial tails prevent accumulated
// line/margin packing loss from stranding text at the end of a long logical row.
TableFragments split_spans(const DocumentState& document,const Table& table,const TableRow& row,double first_capacity,double capacity,std::stop_token stop) {
    TableFragments result;
    if(row.height<=first_capacity+.001) { result.pieces.push_back(row); return result; }
    auto cells=flows(document,table,row,capacity,stop); const auto rows=logical_rows(row,table.id);
    result.next_page=first_capacity+.001<span_start(cells,rows,capacity,stop);
    auto available=result.next_page ? capacity : first_capacity; double offset=0;
    for(std::size_t begin=0;begin<rows.size();) {
        cancelled(stop); std::size_t whole=begin; double used=0;
        while(whole<rows.size()) {
            const auto height=rows[whole].height-(whole==begin ? offset : 0);
            if(used+height>available+.001) break;
            used+=height; ++whole;
        }
        const auto partial=std::min(rows.size(),whole+1); std::optional<SpanPage> page; std::size_t end=whole;
        if(whole<rows.size() && rows[whole].height>capacity+.001) {
            end=partial; page=span_page(cells,rows,begin,end,offset,false,available,capacity,stop);
        }
        if(!page) for(end=whole;end>begin;--end) {
            page=span_page(cells,rows,begin,end,offset,true,available,capacity,stop);
            if(page) break;
        }
        if(!page) for(end=partial;end>begin;--end) {
            page=span_page(cells,rows,begin,end,offset,false,available,capacity,stop);
            if(page) break;
        }
        if(!page) throw std::invalid_argument("This table row cannot split within the supported cell flow profile");
        TableRow piece; piece.height=page->height; piece.rows=std::move(page->rows);
        const auto first=rows[begin].row,last=rows[end-1].row+1;
        for(std::size_t index=0;index<cells.size();++index) {
            cancelled(stop); auto& cell=cells[index]; const auto finish=cell.cell.row+cell.cell.rows;
            if(cell.cell.row>=last || finish<=first) continue;
            auto rectangle=cell.cell; const auto [top,height]=cell_slot(cell,piece.rows); rectangle.top=top; rectangle.height=height;
            rectangle.continues_before=cell.cell.row<first || (cell.cell.row==first && piece.rows.front().continues_before);
            rectangle.continues_after=finish>last || (!page->complete && finish==last);
            place_cell(piece,cell,rectangle,page->ends[index]);
        }
        if(page->complete) { begin=end; offset=0; }
        else {
            offset=std::min(rows[end-1].height,(end-1==begin ? offset : 0)+piece.rows.back().height);
            begin=end-1;
        }
        result.pieces.push_back(std::move(piece)); available=capacity;
    }
    return result;
}

}
// Every connected logical row must opt in. Flexible logical rows can continue
// over multiple physical parts. Nested spans/rotated or
// exact contents can travel intact. Oversized flexible child bands use this
// same gate recursively after enclosing margins and headers reserve space.
// Vertical alignment is applied per physical occurrence.
bool can_split_row(const DocumentState& document,const Table& table,const TableRow& row,double capacity) {
    if(row.rows.empty() || row.rows.front().table!=table.id || row.rows.front().row<table.header_rows) return false;
    const auto roots=logical_rows(row,table.id);
    for(const auto& logical:roots) {
        const auto height=table_row_height(table,logical.row);
        if(!height.allow_split || height.rule==RowHeightRule::exact) return false;
    }
    for(const auto& cell:row.cells) if(cell.table==table.id) {
        const auto& story=find_story(document,cell.story);
        if(story.text_direction!=CellTextDirection::horizontal) return false;
        ObjectId block=0; double headers=0;
        for(const auto& unit:row.units) if(unit.story==cell.story && unit.block.kind==BlockKind::table) {
            if(block!=unit.block.id) { block=unit.block.id; headers=0; }
            const auto& child=find_table(document,block);
            if(unit.row<child.header_rows) headers+=unit.height;
            const auto margins=cell_margins(table,story);
            const double fresh=capacity-headers-margins.top-margins.bottom;
            if(fresh<0) return false;
            if(unit.row>=child.header_rows && unit.height>fresh+.001 && (!unit.nested || !can_split_row(document,child,*unit.nested,fresh))) return false;
        }
    }
    return true;
}
// The same first-fragment calculation drives header reservation and placement.
double row_start_height(const DocumentState& document,const Table& table,const TableRow& input,double capacity,std::stop_token stop) {
    if(!can_split_row(document,table,input,capacity)) return input.height;
    const auto prepared=prepare_nested(document,table,input,capacity,capacity,stop); const auto& row=prepared ? *prepared : input;
    const auto roots=logical_rows(row,table.id);
    if(roots.size()>1 || table_row_height(table,roots.front().row).value>capacity) return span_start(flows(document,table,row,capacity,stop),roots,capacity,stop);
    return std::max<double>(table_row_height(table,row.rows.front().row).value,start_height(flows(document,table,row,capacity,stop),capacity,stop));
}
// Parent rows fragment around independent cell prefixes. Oversized child bands
// first use this same planner; copied geometry retains every source identity.
TableFragments split_row(const DocumentState& document,const Table& table,const TableRow& input,double first_capacity,double capacity,std::stop_token stop) {
    const auto prepared=prepare_nested(document,table,input,first_capacity,capacity,stop); const auto& row=prepared ? *prepared : input;
    if(logical_rows(row,table.id).size()>1 || table_row_height(table,row.rows.front().row).value>capacity) return split_spans(document,table,row,first_capacity,capacity,stop);
    auto cells=flows(document,table,row,capacity,stop); TableFragments result;
    const auto minimum=table_row_height(table,row.rows.front().row).value;
    result.next_page=first_capacity+.001<std::max<double>(minimum,start_height(cells,capacity,stop));
    double available=result.next_page ? capacity : first_capacity,consumed=0;
    if(row.height<=available+.001) { result.pieces.push_back(row); return result; }
    for(;;) {
        cancelled(stop); TableRow piece; piece.rows.push_back(row.rows.front());
        bool remaining=false; double used=std::max(0.,minimum-consumed); std::vector<std::size_t> ends;
        for(const auto& cell:cells) {
            auto end=cell.cursor;
            if(cell.cursor<cell.units.size()) {
                end=prefix(cell,available,capacity,stop);
                if(end==cell.cursor) throw std::invalid_argument("A table cell fragment cannot make progress");
                used=std::max(used,extent(cell,end)); remaining |= end<cell.units.size();
            }
            ends.push_back(end);
        }
        piece.height=remaining ? available : used;
        auto& logical=piece.rows.front(); logical.top=0; logical.height=piece.height; logical.source_height=row.height; logical.continues_before=!result.pieces.empty(); logical.continues_after=remaining;
        for(std::size_t index=0;index<cells.size();++index) {
            auto rectangle=cells[index].cell; rectangle.top=0; rectangle.height=piece.height;
            rectangle.continues_before=!result.pieces.empty(); rectangle.continues_after=remaining;
            place_cell(piece,cells[index],rectangle,ends[index]);
        }
        consumed+=piece.height; result.pieces.push_back(std::move(piece));
        if(!remaining) return result;
        available=capacity;
    }
}
}
