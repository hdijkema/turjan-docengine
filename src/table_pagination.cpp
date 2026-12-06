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
    const auto gap=!cursor ? unit.top-cell.margins.top : cell.block_index[cursor]==cell.block_index[cursor-1] ? 0 : unit.top-cell.units[cursor-1]->top-cell.units[cursor-1]->height;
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
// Borrow flat slices measured in layout.cpp. One block is a direct paragraph or
// a child table's sequence of intact bands; grandchildren stay inside those bands.
std::vector<CellFlow> flows(const DocumentState& document,const Table& table,const TableRow& row,double capacity,std::stop_token stop) {
    std::vector<CellFlow> result;
    for(const auto& cell:row.cells) if(cell.table==table.id) {
        cancelled(stop); CellFlow flow{cell,find_story(document,cell.story).margins,&row};
        for(const auto& unit:row.units) if(unit.story==cell.story) flow.units.push_back(&unit);
        if(flow.units.empty()) throw std::invalid_argument("Table cell has no measured units");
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
                const auto gap=begin ? flow.units[begin]->top-flow.units[begin-1]->top-flow.units[begin-1]->height : flow.units[begin]->top-flow.margins.top;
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
void parent_caret(TableRow& piece,const CellFlow& cell) {
    const LineBox* candidate=nullptr; bool consumed=false;
    for(std::size_t n=0;n<cell.units.size();++n) if(cell.units[n]->block.kind==BlockKind::paragraph) {
        const auto& range=cell.units[n]->lines;
        if(n<cell.cursor) { candidate=&cell.measured->lines[range.first+range.count-1]; consumed=true; }
        else if(!candidate) { candidate=&cell.measured->lines[range.first]; break; }
    }
    if(!candidate) throw std::invalid_argument("Table cell has no direct caret paragraph");
    auto line=*candidate; const auto at=consumed ? line.last : line.first;
    line.first=at; line.last=at; line.runs.clear(); line.clusters.clear(); line.carets={{at,line.left}}; line.width=0;
    shift_line(line,cell.margins.top-line.top); piece.lines.push_back(std::move(line));
}
}
// Parent rows remain opt-in and top-aligned. Nested vertical spans/rotated or
// exact contents can travel intact; every child band plus its repeat prefix
// must fit a fresh containing cell. Splitting such a band is a later profile.
bool can_split_row(const DocumentState& document,const Table& table,const TableRow& row,double capacity) {
    if(row.rows.empty() || row.rows.front().table!=table.id || row.rows.front().row<table.header_rows) return false;
    if(std::count_if(row.rows.begin(),row.rows.end(),[&](const auto& r) { return r.table==table.id; })!=1) return false;
    const auto height=table_row_height(table,row.rows.front().row);
    if(!height.allow_split || height.rule==RowHeightRule::exact || height.value>capacity) return false;
    for(const auto& cell:row.cells) if(cell.table==table.id) {
        const auto& story=find_story(document,cell.story);
        if(cell.rows!=1 || story.vertical_alignment!=CellVerticalAlignment::top || story.text_direction!=CellTextDirection::horizontal) return false;
        ObjectId block=0; double headers=0;
        for(const auto& unit:row.units) if(unit.story==cell.story && unit.block.kind==BlockKind::table) {
            if(block!=unit.block.id) { block=unit.block.id; headers=0; }
            const auto& child=find_table(document,block);
            if(unit.row<child.header_rows) headers+=unit.height;
            if(headers+(unit.row<child.header_rows ? 0 : unit.height)+story.margins.top+story.margins.bottom>capacity+.001) return false;
        }
    }
    return true;
}
// The same first-fragment calculation drives header reservation and placement.
double row_start_height(const DocumentState& document,const Table& table,const TableRow& row,double capacity,std::stop_token stop) {
    if(!can_split_row(document,table,row,capacity)) return row.height;
    return std::max<double>(table_row_height(table,row.rows.front().row).value,start_height(flows(document,table,row,capacity,stop),capacity,stop));
}
// Parent rows fragment around independent cell prefixes. Child rows are copied
// intact, with repeated child headers when a piece starts inside that child table.
TableFragments split_row(const DocumentState& document,const Table& table,const TableRow& row,double first_capacity,double capacity,std::stop_token stop) {
    auto cells=flows(document,table,row,capacity,stop); TableFragments result;
    const auto minimum=table_row_height(table,row.rows.front().row).value;
    result.next_page=first_capacity+.001<std::max<double>(minimum,start_height(cells,capacity,stop));
    double available=result.next_page ? capacity : first_capacity,consumed=0;
    if(row.height<=available+.001) { result.pieces.push_back(row); return result; }
    for(;;) {
        cancelled(stop); TableRow piece; piece.rows.push_back(row.rows.front());
        bool remaining=false; double used=std::max(0.,minimum-consumed);
        for(auto& cell:cells) {
            auto rectangle=cell.cell; rectangle.top=0; piece.cells.push_back(rectangle);
            const auto own_first=piece.lines.size();
            if(cell.cursor<cell.units.size()) {
                const auto end=prefix(cell,available,capacity,stop);
                if(end==cell.cursor) throw std::invalid_argument("A table cell fragment cannot make progress");
                used=std::max(used,extent(cell,end));
                const auto& group=cell.blocks[cell.block_index[cell.cursor]];
                if(repeated_height(cell,cell.cursor)>0) {
                    const auto shift=cell.margins.top-cell.units[group.begin]->top;
                    for(auto n=group.begin;n<group.first_data;++n) emit_unit(piece,cell,*cell.units[n],shift,true);
                }
                const auto shift=-origin(cell,cell.cursor);
                for(auto n=cell.cursor;n<end;++n) emit_unit(piece,cell,*cell.units[n],shift,false);
                cell.cursor=end; remaining |= end<cell.units.size();
            }
            if(std::none_of(piece.lines.begin()+static_cast<std::ptrdiff_t>(own_first),piece.lines.end(),[&](const auto& line) { return line.story==cell.cell.story; })) parent_caret(piece,cell);
        }
        piece.height=remaining ? available : used;
        auto& logical=piece.rows.front(); logical.top=0; logical.height=piece.height; logical.source_height=row.height; logical.continues_before=!result.pieces.empty(); logical.continues_after=remaining;
        for(auto& cell:piece.cells) if(cell.table==table.id) { cell.height=piece.height; cell.continues_before=!result.pieces.empty(); cell.continues_after=remaining; }
        consumed+=piece.height; result.pieces.push_back(std::move(piece));
        if(!remaining) return result;
        available=capacity;
    }
}
}
