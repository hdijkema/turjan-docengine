// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/document.h"
#include <algorithm>
#include <numeric>
#include <unordered_set>
namespace turjan {
// New split/band cells inherit an existing owner without cloning its contents.
StoryId Edit::new_table_cell(ObjectId table,StoryId neighbor) {
    const auto& blocks=find_story(draft_,neighbor).blocks;
    const auto paragraph=std::find_if(blocks.begin(),blocks.end(),[](const auto& b) { return b.kind==BlockKind::paragraph; })->id;
    auto style=find_paragraph(draft_,paragraph).style; style.layout.page_break_before=false;
    const auto definition=find_paragraph(draft_,paragraph).style_definition;
    const auto cell=allocate_id(); draft_.stories.push_back({cell,StoryKind::table_cell,table,{}});
    const auto id=append_paragraph(cell,""); mutations_.back().second=paragraph; mutations_.back().offset=0;
    if(definition) apply_named_style(id,definition);
    set_style(id,style); return cell;
}
// Canonical owner order is independent of creation order. Retire explicit unit
// extents so rectangular documents keep their historical checkpoint profile.
void Edit::assign_table(Table table) {
    std::vector<std::size_t> order(table.cells.size()); std::iota(order.begin(),order.end(),0);
    std::sort(order.begin(),order.end(),[&](auto a,auto b) { const auto& x=table.spans[a]; const auto& y=table.spans[b]; return x.row<y.row || (x.row==y.row && x.column<y.column); });
    const auto cells=table.cells; const auto spans=table.spans;
    bool unit=table.cells.size()==table.rows*table.columns;
    for(std::size_t i=0;i<order.size();++i) { table.cells[i]=cells[order[i]]; table.spans[i]=spans[order[i]]; unit &= table.spans[i]==TableCellAddress{i/table.columns,i%table.columns}; }
    if(unit) table.spans.clear();
    validate_table_grid(table); validate_table_widths(table);
    for(auto& stored:draft_.tables) if(stored.id==table.id) { stored=std::move(table); changed_=true; return; }
    throw std::out_of_range("Unknown table id");
}
// Moving complete block sequences preserves text/style/anchor/object identities;
// only redundant owning stories disappear. Immutable history restores them exactly.
StoryId Edit::merge_table_cells(ObjectId id,TableCellAddress rectangle) {
    validate_structure(draft_);
    auto table=find_table(draft_,id); const auto box=table_rectangle(table,rectangle);
    const auto extents=table_cell_extents(table); const auto survivor=table_cell_at(table,box.row,box.column);
    std::unordered_set<StoryId> selected;
    std::vector<Block> blocks;
    for(std::size_t i=0;i<table.cells.size();++i) {
        const auto& a=extents[i];
        if(a.row>=box.row && a.row<box.row+box.rows && a.column>=box.column && a.column<box.column+box.columns) {
            selected.insert(table.cells[i]); const auto& owned=find_story(draft_,table.cells[i]).blocks;
            blocks.insert(blocks.end(),owned.begin(),owned.end());
        }
    }
    if(selected.size()==1) return survivor;
    story(survivor).blocks=std::move(blocks);
    std::erase_if(draft_.stories,[&](const auto& s) { return s.id!=survivor && selected.contains(s.id); });
    auto result=table; result.cells.clear(); result.spans.clear();
    for(std::size_t i=0;i<table.cells.size();++i) {
        if(selected.contains(table.cells[i]) && table.cells[i]!=survivor) continue;
        result.cells.push_back(table.cells[i]); result.spans.push_back(table.cells[i]==survivor ? box : extents[i]);
    }
    assign_table(std::move(result)); return survivor;
}
// Refining the shared grid preserves unrelated coverage and horizontal extents.
// Source contents stay in the upper-left result; additional owners start empty.
void Edit::split_table_cell(ObjectId id,StoryId cell,std::size_t rows,std::size_t columns) {
    validate_structure(draft_);
    auto table=find_table(draft_,id); const auto address=table_cell_address(table,cell);
    if(!address) throw std::invalid_argument("Split cell must belong to this table");
    if(!rows || !columns || rows>64 || columns>64) throw std::invalid_argument("Split dimensions must be 1 to 64");
    if(rows==1 && columns==1) return;
    const auto rf=rows/std::gcd(rows,address->rows),cf=columns/std::gcd(columns,address->columns);
    if(table.rows>64/rf || table.columns>64/cf) throw std::invalid_argument("Refined table dimensions cannot exceed 64");
    table.spans=table_cell_extents(table);
    for(auto& a:table.spans) { a.row*=rf; a.rows*=rf; a.column*=cf; a.columns*=cf; }
    const auto target=TableCellAddress{address->row*rf,address->column*cf,address->rows*rf,address->columns*cf};
    table.rows*=rf; table.columns*=cf;
    if(cf>1 && !table.column_widths.empty()) {
        std::vector<Twips> widths;
        for(auto width:table.column_widths) for(std::size_t c=0;c<cf;++c) widths.push_back(static_cast<Twips>(width/cf+(c<std::size_t(width%cf) ? 1 : 0)));
        table.column_widths=std::move(widths); validate_table_widths(table);
    }
    const auto index=std::size_t(std::find(table.cells.begin(),table.cells.end(),cell)-table.cells.begin());
    for(std::size_t r=0;r<rows;++r) for(std::size_t c=0;c<columns;++c) {
        const TableCellAddress part{target.row+r*(target.rows/rows),target.column+c*(target.columns/columns),target.rows/rows,target.columns/columns};
        if(!r && !c) table.spans[index]=part;
        else { table.cells.push_back(new_table_cell(id,cell)); table.spans.push_back(part); }
    }
    assign_table(std::move(table));
}
} // namespace turjan
