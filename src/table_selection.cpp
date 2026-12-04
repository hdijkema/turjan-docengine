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
std::string plain(const DocumentState& state,StoryId story) {
    std::string text; bool first=true;
    for(const auto& block:find_story(state,story).blocks) {
        if(!first) text+='\n'; first=false;
        if(block.kind==BlockKind::paragraph) text+=find_paragraph(state,block.id).text;
        else {
            const auto& table=find_table(state,block.id);
            for(std::size_t n=0;n<table.cells.size();++n) {
                if(n) text+=n%table.columns ? '\t' : '\n';
                text+=plain(state,table.cells[n]);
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
    cells_.emplace(CellAnchors{id,std::move(anchor),std::move(focus),kind});
    const auto range=*table_selection();
    const Position caret{first_paragraph(*state,table.cells[range.row*table.columns+range.column]),0};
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
    const auto found=std::find_if(state->tables.begin(),state->tables.end(),[&](const auto& t) { return t.id==cells_->table; });
    if(found==state->tables.end()) return {};
    const auto& table=*found;
    const auto first=paragraph_story(*state,cells_->first.value().first.position.paragraph);
    const auto last=paragraph_story(*state,cells_->last.value().first.position.paragraph);
    const auto a=std::find(table.cells.begin(),table.cells.end(),first),b=std::find(table.cells.begin(),table.cells.end(),last);
    if(a==table.cells.end() || b==table.cells.end()) return {};
    const auto ai=static_cast<std::size_t>(a-table.cells.begin()),bi=static_cast<std::size_t>(b-table.cells.begin());
    auto r=std::min(ai/table.columns,bi/table.columns),c=std::min(ai%table.columns,bi%table.columns);
    auto rows=std::max(ai/table.columns,bi/table.columns)-r+1,columns=std::max(ai%table.columns,bi%table.columns)-c+1;
    if(cells_->kind==TableSelectionKind::rows || cells_->kind==TableSelectionKind::table) { c=0; columns=table.columns; }
    if(cells_->kind==TableSelectionKind::columns || cells_->kind==TableSelectionKind::table) { r=0; rows=table.rows; }
    return TableCellRange{table.id,r,c,rows,columns,cells_->kind};
}
void TextEditor::clear_table_selection() noexcept { cells_.reset(); }
std::vector<StoryId> TextEditor::selected_cell_stories() const {
    const auto range=table_selection(); if(!range) return {};
    const auto state=document_->snapshot(); const auto& table=find_table(*state,range->table);
    std::vector<StoryId> result;
    for(auto r=range->row;r<range->row+range->rows;++r) for(auto c=range->column;c<range->column+range->columns;++c)
        result.push_back(table.cells[r*table.columns+c]);
    return result;
}
std::vector<ParagraphId> TextEditor::selected_paragraphs() const {
    const auto state=document_->snapshot(); std::vector<ParagraphId> result;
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
// Plain-text clipboard uses quoted TSV for fields containing tabs/newlines/quotes.
std::string TextEditor::selected_table_text() const {
    const auto range=table_selection(); if(!range) return {};
    const auto state=document_->snapshot(); const auto& table=find_table(*state,range->table);
    std::string result;
    for(auto r=range->row;r<range->row+range->rows;++r) {
        if(r!=range->row) result+='\n';
        for(auto c=range->column;c<range->column+range->columns;++c) {
            if(c!=range->column) result+='\t';
            const auto text=plain(*state,table.cells[r*table.columns+c]);
            const bool quote=text.find_first_of("\t\n\"")!=std::string::npos;
            if(quote) result+='"';
            for(auto ch:text) { result+=ch; if(quote && ch=='"') result+='"'; }
            if(quote) result+='"';
        }
    }
    return result;
}
} // namespace turjan
