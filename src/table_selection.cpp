// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/text_editor.h"
#include <algorithm>
namespace turjan {
namespace {
ParagraphId first_paragraph(const DocumentState& state,StoryId story) {
    for(const auto& block:find_story(state,story).blocks) if(block.kind==BlockKind::paragraph) return block.id;
    throw std::invalid_argument("Cell has no direct paragraph");
}
// Text order follows owned blocks, including nested grids, never registry order.
void paragraphs(const DocumentState& state,StoryId story,std::vector<ParagraphId>& out) {
    for(const auto& block:find_story(state,story).blocks) {
        if(block.kind==BlockKind::paragraph) out.push_back(block.id);
        else for(auto cell:find_table(state,block.id).cells) paragraphs(state,cell,out);
    }
}
std::string plain(const DocumentState& state,StoryId story,std::size_t begin=0,std::size_t end=~std::size_t{}) {
    std::string text; bool first=true;
    const auto& blocks=find_story(state,story).blocks;
    for(auto i=begin;i<blocks.size() && i<=end;++i) {
        const auto& block=blocks[i];
        if(!first) text+='\n'; first=false;
        if(block.kind==BlockKind::paragraph) text+=find_paragraph(state,block.id).text;
        else {
            const auto& table=find_table(state,block.id);
            for(std::size_t r=0;r<table.rows;++r) for(std::size_t c=0;c<table.columns;++c) {
                if(r || c) text+=c ? '\t' : '\n';
                const auto owner=table_cell_at(table,r,c); const auto a=table_cell_address(table,owner).value();
                if(a.row==r && a.column==c) text+=plain(state,owner);
            }
        }
    }
    return text;
}
}
// Two independent collapsed LiveRanges retain each endpoint's exact history while
// respecting the existing prohibition on cross-story text ranges.
void TextEditor::select_cells(ObjectId id,StoryId first,StoryId last,TableSelectionKind kind) {
    const auto state=document_->snapshot(); const auto& table=find_table(*state,id);
    if(kind!=TableSelectionKind::cells && kind!=TableSelectionKind::rows && kind!=TableSelectionKind::columns && kind!=TableSelectionKind::table)
        throw std::invalid_argument("Unknown table selection kind");
    for(auto cell:{first,last}) if(std::find(table.cells.begin(),table.cells.end(),cell)==table.cells.end())
        throw std::invalid_argument("Selection cells must belong to one table");
    const Position a{first_paragraph(*state,first),0},b{first_paragraph(*state,last),0};
    auto anchor=document_->track({{a,Affinity::before},{a,Affinity::before}});
    auto focus=document_->track({{b,Affinity::before},{b,Affinity::before}});
    blocks_.reset();
    cells_.emplace(CellAnchors{id,std::move(anchor),std::move(focus),kind});
    const auto range=*table_selection();
    const Position caret{first_paragraph(*state,table_cell_at(table,range.row,range.column)),0};
    selected_.reposition({{caret},{caret}}); typing_style_.reset(); break_group();
}
void TextEditor::select_table(TableSelectionKind kind) {
    const auto state=document_->snapshot();
    const auto& cell=find_story(*state,paragraph_story(*state,selection().last.position.paragraph));
    if(cell.kind!=StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
    select_cells(cell.owner,cell.id,cell.id,kind);
}
// Resolve stable anchors against current topology. A removed owner is inactive;
// its tracked endpoints and owner ID can become valid again after Undo.
std::optional<TableCellRange> TextEditor::table_selection() const {
    if(!cells_) return {};
    const auto state=document_->snapshot();
    const auto first=paragraph_story(*state,cells_->first.value().first.position.paragraph);
    const auto last=paragraph_story(*state,cells_->last.value().first.position.paragraph);
    const auto& owner=find_story(*state,first);
    if(owner.kind!=StoryKind::table_cell || find_story(*state,last).owner!=owner.owner || find_story(*state,last).kind!=StoryKind::table_cell) return {};
    const auto& table=find_table(*state,owner.owner);
    const auto a=table_cell_address(table,first),b=table_cell_address(table,last);
    if(!a || !b) return {};
    auto r=std::min(a->row,b->row),c=std::min(a->column,b->column);
    auto rows=std::max(a->row+a->rows,b->row+b->rows)-r,columns=std::max(a->column+a->columns,b->column+b->columns)-c;
    if(cells_->kind==TableSelectionKind::rows || cells_->kind==TableSelectionKind::table) { c=0; columns=table.columns; }
    if(cells_->kind==TableSelectionKind::columns || cells_->kind==TableSelectionKind::table) { r=0; rows=table.rows; }
    const auto box=table_rectangle(table,{r,c,rows,columns});
    return TableCellRange{table.id,box.row,box.column,box.rows,box.columns,cells_->kind};
}
// Content moves retain paragraph IDs, so the existing text/grid registrations
// resolve naturally through publication and exact snapshot Undo.
void TextEditor::merge_cells() {
    if(!table_selection()) select_table(TableSelectionKind::cells);
    const auto range=*table_selection(); break_group();
    document_->edit("Merge cells",[&](Edit& edit) { edit.merge_table_cells(range.table,{range.row,range.column,range.rows,range.columns}); });
    typing_style_.reset();
}
void TextEditor::split_cell(std::size_t rows,std::size_t columns) {
    const auto state=document_->snapshot();
    const auto& owner=find_story(*state,paragraph_story(*state,selection().last.position.paragraph));
    if(owner.kind!=StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
    if(table_selection() && selected_cell_stories().size()!=1) throw std::invalid_argument("Select one cell to split");
    break_group();
    document_->edit("Split cell",[&](Edit& edit) { edit.split_table_cell(owner.owner,owner.id,rows,columns); });
    typing_style_.reset();
}
// Splits use the first selected logical row, or the caret owner's anchor row.
// Stable paragraph anchors follow reparented owners without text replacement.
ObjectId TextEditor::split_table() {
    const auto state=document_->snapshot();
    const auto& owner=find_story(*state,paragraph_story(*state,selection().last.position.paragraph));
    if(owner.kind!=StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
    const auto range=table_selection();
    const auto row=range ? range->row : table_cell_address(find_table(*state,owner.owner),owner.id)->row;
    break_group(); ObjectId lower=0;
    document_->edit("Split table",[&](Edit& edit) { lower=edit.split_table(owner.owner,row); });
    typing_style_.reset(); return lower;
}
// Reparenting changes the current table but never replaces selected text IDs.
void TextEditor::join_table() {
    const auto state=document_->snapshot();
    const auto& owner=find_story(*state,paragraph_story(*state,selection().last.position.paragraph));
    if(owner.kind!=StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
    break_group();
    document_->edit("Join tables",[&](Edit& edit) { edit.join_tables(owner.owner); });
    typing_style_.reset();
}
// A merged caret covers all of its logical rows; structural scopes use the same
// closed rectangle as selections, without recursively changing nested tables.
void TextEditor::set_row_height(TableRowHeight height) {
    const auto state=document_->snapshot(); auto range=table_selection();
    if(!range) {
        const auto& cell=find_story(*state,paragraph_story(*state,selection().last.position.paragraph));
        if(cell.kind!=StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
        const auto a=table_cell_address(find_table(*state,cell.owner),cell.id).value();
        range=TableCellRange{cell.owner,a.row,a.column,a.rows,a.columns,TableSelectionKind::cells};
    }
    break_group();
    document_->edit("Row height",[&](Edit& edit) { for(auto r=range->row;r<range->row+range->rows;++r) edit.set_table_row_height(range->table,r,height); });
}
// Read current canonical rows, including values authored by another editor.
std::optional<TableRowHeight> TextEditor::row_height() const {
    const auto state=document_->snapshot(); auto range=table_selection();
    if(!range) {
        const auto& cell=find_story(*state,paragraph_story(*state,selection().last.position.paragraph));
        if(cell.kind!=StoryKind::table_cell) return {};
        const auto a=table_cell_address(find_table(*state,cell.owner),cell.id).value();
        range=TableCellRange{cell.owner,a.row,a.column,a.rows,a.columns,TableSelectionKind::cells};
    }
    const auto& table=find_table(*state,range->table); const auto value=table_row_height(table,range->row);
    for(auto r=range->row;r<range->row+range->rows;++r) if(table_row_height(table,r)!=value) return {};
    return value;
}
// Structural scope enumerates each owner once, so merged coverage and nested
// tables do not cause duplicate or recursive cell-property changes.
void TextEditor::align_cells_vertically(CellVerticalAlignment alignment) {
    auto cells=selected_cell_stories();
    if(cells.empty()) {
        const auto state=document_->snapshot(); const auto id=paragraph_story(*state,selection().last.position.paragraph);
        if(find_story(*state,id).kind!=StoryKind::table_cell) throw std::invalid_argument("Place the caret inside a table");
        cells.push_back(id);
    }
    break_group();
    document_->edit("Cell vertical alignment",[&](Edit& edit) { for(auto cell:cells) edit.set_cell_vertical_alignment(cell,alignment); });
}
// No view cache: a second window sees current formatting immediately on selection
// refresh, while Undo/Redo restores the same owning stories and their properties.
std::optional<CellVerticalAlignment> TextEditor::cell_vertical_alignment() const {
    const auto state=document_->snapshot(); auto cells=selected_cell_stories();
    if(cells.empty()) {
        const auto id=paragraph_story(*state,selection().last.position.paragraph);
        if(find_story(*state,id).kind!=StoryKind::table_cell) return {};
        cells.push_back(id);
    }
    const auto value=find_story(*state,cells.front()).vertical_alignment;
    for(auto cell:cells) if(find_story(*state,cell).vertical_alignment!=value) return {};
    return value;
}
void TextEditor::clear_table_selection() noexcept { cells_.reset(); }
std::vector<StoryId> TextEditor::selected_cell_stories() const {
    const auto range=table_selection(); if(!range) return {};
    const auto state=document_->snapshot(); const auto& table=find_table(*state,range->table);
    std::vector<StoryId> result;
    const auto extents=table_cell_extents(table);
    for(std::size_t i=0;i<table.cells.size();++i) {
        const auto& a=extents[i];
        if(a.row>=range->row && a.row<range->row+range->rows && a.column>=range->column && a.column<range->column+range->columns) result.push_back(table.cells[i]);
    }
    return result;
}
std::vector<ParagraphId> TextEditor::selected_paragraphs() const {
    const auto state=document_->snapshot(); std::vector<ParagraphId> result;
    if(const auto range=block_selection()) {
        const auto& blocks=find_story(*state,range->story).blocks;
        for(auto i=range->first;i<=range->last;++i) {
            if(blocks[i].kind==BlockKind::paragraph) {
                if(!blocks_->entire && i==range->last && i>range->first && blocks[i].id==range->last_position.paragraph && range->last_position.byte_offset==0) continue;
                result.push_back(blocks[i].id);
            }
            else for(auto cell:find_table(*state,blocks[i].id).cells) paragraphs(*state,cell,result);
        }
        return result;
    }
    for(auto cell:selected_cell_stories()) paragraphs(*state,cell,result);
    if(!result.empty()) return result;
    const auto range=selection();
    const auto& blocks=find_story(*state,paragraph_story(*state,range.first.position.paragraph)).blocks;
    auto a=std::find(blocks.begin(),blocks.end(),Block{BlockKind::paragraph,range.first.position.paragraph});
    auto b=std::find(blocks.begin(),blocks.end(),Block{BlockKind::paragraph,range.last.position.paragraph});
    if(paragraph_story(*state,range.first.position.paragraph)!=paragraph_story(*state,range.last.position.paragraph) || a==blocks.end() || b==blocks.end())
        throw std::invalid_argument("Paragraph selection cannot cross stories");
    if(a>b) std::swap(a,b);
    for(auto at=a;at<=b;++at) {
        if(at->kind!=BlockKind::paragraph) throw std::invalid_argument("Paragraph selection cannot cross a table");
        result.push_back(at->id);
    }
    return result;
}
// Mixed intervals project source order, preserving table row/column separators.
std::string TextEditor::selected_document_text() const {
    const auto range=block_selection(); if(!range) return {};
    const auto state=document_->snapshot(); const auto& blocks=find_story(*state,range->story).blocks;
    std::string result;
    for(auto i=range->first;i<=range->last;++i) {
        if(i!=range->first) result+='\n';
        if(blocks[i].kind==BlockKind::table) result+=plain(*state,range->story,i,i);
        else { const auto [begin,end]=selected_interval(blocks[i].id); result+=find_paragraph(*state,blocks[i].id).text.substr(begin,end-begin); }
    }
    return result;
}
// Plain-text clipboard uses quoted TSV for fields containing tabs/newlines/quotes.
std::string TextEditor::selected_table_text() const {
    const auto range=table_selection(); if(!range) return {};
    const auto state=document_->snapshot(); const auto& table=find_table(*state,range->table);
    std::string result;
    for(auto r=range->row;r<range->row+range->rows;++r) {
        if(r!=range->row) result+='\n';
        for(auto c=range->column;c<range->column+range->columns;++c) {
            if(c!=range->column) result+='\t';
            const auto owner=table_cell_at(table,r,c); const auto a=table_cell_address(table,owner).value();
            const auto text=a.row==r && a.column==c ? plain(*state,owner) : std::string{};
            const bool quote=text.find_first_of("\t\n\"")!=std::string::npos;
            if(quote) result+='"';
            for(auto ch:text) { result+=ch; if(quote && ch=='"') result+='"'; }
            if(quote) result+='"';
        }
    }
    return result;
}
} // namespace turjan
