// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/document.h"
#include <algorithm>
#include <numeric>
#include <map>
#include <tuple>
#include <unordered_set>
namespace turjan {
namespace {
// Structural neighbors belong to ordered parent blocks, never registry order.
std::pair<StoryId,std::size_t> table_block(const DocumentState& state,ObjectId id) {
    for(const auto& parent:state.stories) for(std::size_t i=0;i<parent.blocks.size();++i)
        if(parent.blocks[i]==Block{BlockKind::table,id}) return {parent.id,i};
    throw std::invalid_argument("Table has no parent block");
}
ParagraphId direct_paragraph(const DocumentState& state,StoryId id) {
    for(const auto& block:find_story(state,id).blocks) if(block.kind==BlockKind::paragraph) return block.id;
    throw std::invalid_argument("Cell has no direct paragraph");
}
// An empty paragraph can still own fields/bookmarks/attachments or be the only
// direct paragraph in its story. Such authored structure must not be discarded.
bool expendable_separator(const DocumentState& state,const Story& parent,ParagraphId id) {
    if(id==1 || !find_paragraph(state,id).text.empty()) return false;
    std::size_t paragraphs=0;
    for(const auto& block:parent.blocks) if(block.kind==BlockKind::paragraph) ++paragraphs;
    if(paragraphs<2) return false;
    for(const auto& bookmark:state.bookmarks)
        if(bookmark.range.first.position.paragraph==id || bookmark.range.last.position.paragraph==id) return false;
    for(const auto& field:state.fields) if(field.at.position.paragraph==id) return false;
    return true;
}
}
bool table_split_allowed(const Table& table,std::size_t row) {
    if(!row || row>=table.rows || table.rows>64 || table.columns>64) return false;
    for(const auto& a:table_cell_extents(table)) if(a.row<row && row<a.row+a.rows) return false;
    return true;
}
// The same conservative compatibility contract drives menu state and mutation.
std::optional<ObjectId> table_join_candidate(const DocumentState& state,ObjectId id) {
    const auto& first=find_table(state,id); const auto [owner,index]=table_block(state,id);
    const auto& parent=find_story(state,owner); auto next=index+1;
    if(next==parent.blocks.size()) return {};
    if(parent.blocks[next].kind==BlockKind::paragraph) {
        if(!expendable_separator(state,parent,parent.blocks[next].id)) return {};
        ++next;
    }
    if(next==parent.blocks.size() || parent.blocks[next].kind!=BlockKind::table) return {};
    const auto& second=find_table(state,parent.blocks[next].id);
    if(first.columns!=second.columns || first.column_widths!=second.column_widths || first.properties!=second.properties) return {};
    if(first.rows>64 || first.columns>64 || second.rows>64-first.rows) return {};
    if(second.header_rows && first.header_rows!=first.rows) return {};
    return second.id;
}
// New split/band cells inherit an existing owner without cloning its contents.
StoryId Edit::new_table_cell(ObjectId table,StoryId neighbor) {
    const auto alignment=find_story(draft_,neighbor).vertical_alignment;
    const auto margins=find_story(draft_,neighbor).margins;
    const auto shading=find_story(draft_,neighbor).shading;
    const auto direction=find_story(draft_,neighbor).text_direction;
    const auto options=find_story(draft_,neighbor).cell_options;
    const auto& blocks=find_story(draft_,neighbor).blocks;
    const auto paragraph=std::find_if(blocks.begin(),blocks.end(),[](const auto& b) { return b.kind==BlockKind::paragraph; })->id;
    auto style=find_paragraph(draft_,paragraph).style; style.layout.page_break_before=false;
    const auto definition=find_paragraph(draft_,paragraph).style_definition;
    const auto cell=allocate_id(); draft_.stories.push_back({cell,StoryKind::table_cell,table,{},alignment,margins,shading,direction,options});
    const auto id=append_paragraph(cell,""); mutations_.back().second=paragraph; mutations_.back().offset=0;
    if(definition) apply_named_style(id,definition);
    set_style(id,style); return cell;
}
// Cell formatting belongs to the stable owner, not to its text paragraphs or a
// parallel table-index map. Existing snapshot history supplies atomic restoration.
void Edit::set_cell_vertical_alignment(StoryId cell,CellVerticalAlignment alignment) {
    if(alignment!=CellVerticalAlignment::top && alignment!=CellVerticalAlignment::center && alignment!=CellVerticalAlignment::bottom)
        throw std::invalid_argument("Invalid cell vertical alignment");
    auto& owner=story(cell);
    if(owner.kind!=StoryKind::table_cell) throw std::invalid_argument("Vertical alignment requires a table cell");
    if(owner.vertical_alignment==alignment) return;
    owner.vertical_alignment=alignment; changed_=true;
}
// Cell padding follows stable owners and is independent of text/paragraph styles.
void Edit::set_cell_margins(StoryId cell,const CellMargins& margins) {
    validate_cell_margins(margins); auto& owner=story(cell);
    if(owner.kind!=StoryKind::table_cell) throw std::invalid_argument("Margins require a table cell");
    if(cell_margins(find_table(draft_,owner.owner),owner)==margins) return;
    owner.margins=margins; owner.cell_options.inherit_margins=false; changed_=true;
}
// Inheritance is a live relationship; opting out starts from visible padding.
void Edit::set_cell_options(StoryId cell,const CellOptions& options) {
    auto& owner=story(cell);
    if(owner.kind!=StoryKind::table_cell) throw std::invalid_argument("Options require a table cell");
    if(owner.cell_options==options) return;
    if(owner.cell_options.inherit_margins && !options.inherit_margins) owner.margins=cell_margins(find_table(draft_,owner.owner),owner);
    owner.cell_options=options; changed_=true;
}
void Edit::set_cell_shading(StoryId cell,const CellShading& shading) {
    validate_cell_shading(shading); auto& owner=story(cell);
    if(owner.kind!=StoryKind::table_cell) throw std::invalid_argument("Shading requires a cell");
    if(owner.shading==shading) return;
    owner.shading=shading; changed_=true;
}
// Text orientation belongs to the unique cell owner, not a copied run style.
void Edit::set_cell_text_direction(StoryId cell,CellTextDirection direction) {
    if(static_cast<unsigned>(direction)>2) throw std::invalid_argument("Invalid cell text direction");
    auto& owner=story(cell);
    if(owner.kind!=StoryKind::table_cell) throw std::invalid_argument("Text direction requires a table cell");
    if(owner.text_direction==direction) return;
    owner.text_direction=direction; changed_=true;
}
// Only the prefix is authored. Copies are derived page geometry, never stories.
void Edit::set_table_header_rows(ObjectId id,std::size_t count) {
    auto table=find_table(draft_,id); table.header_rows=count; validate_table_headers(table);
    for(auto& stored:draft_.tables) if(stored.id==id) {
        if(stored.header_rows==count) return;
        stored.header_rows=count; changed_=true; return;
    }
}
// One shared map handles partial merged-edge contacts without opposing overrides.
// Publication remains one ordinary transaction, with stable text/story identities.
void Edit::format_table_borders(ObjectId id,TableCellAddress box,BorderScope scope,std::optional<CellBorder> border) {
    auto table=find_table(draft_,id); box=table_rectangle(table,box);
    if(static_cast<unsigned>(scope)>static_cast<unsigned>(BorderScope::vertical)) throw std::invalid_argument("Invalid border scope");
    if(border) validate_cell_border(*border);
    if(table.properties.right_to_left) {
        if(scope==BorderScope::left) scope=BorderScope::right;
        else if(scope==BorderScope::right) scope=BorderScope::left;
    }
    using Key=std::tuple<bool,std::size_t,std::size_t>; std::map<Key,CellBorder> edges;
    for(const auto& edge:table.borders) edges.emplace(Key{edge.horizontal,edge.row,edge.column},edge.style);
    auto apply=[&](bool horizontal,std::size_t row,std::size_t column,bool outside,BorderScope side) {
        const bool include=scope==BorderScope::all || (scope==BorderScope::outside && outside) || (scope==BorderScope::inside && !outside) ||
            (scope==side && outside) || (scope==BorderScope::horizontal && horizontal && !outside) || (scope==BorderScope::vertical && !horizontal && !outside);
        if(!include) return;
        const Key key{horizontal,row,column}; if(border) edges[key]=*border; else edges.erase(key);
    };
    for(auto r=box.row;r<=box.row+box.rows;++r) for(auto c=box.column;c<box.column+box.columns;++c)
        apply(true,r,c,r==box.row || r==box.row+box.rows,r==box.row ? BorderScope::top : BorderScope::bottom);
    for(auto c=box.column;c<=box.column+box.columns;++c) for(auto r=box.row;r<box.row+box.rows;++r)
        apply(false,r,c,c==box.column || c==box.column+box.columns,c==box.column ? BorderScope::left : BorderScope::right);
    std::vector<TableBorder> result; for(const auto& [key,style]:edges) result.push_back({std::get<0>(key),std::get<1>(key),std::get<2>(key),style});
    if(result==table.borders) return;
    table.borders=std::move(result); table.spans=table_cell_extents(table); assign_table(std::move(table));
}
// Build and validate privately, so invalid dimensions never partially change rows.
void Edit::set_table_row_height(ObjectId id,std::size_t row,TableRowHeight height) {
    auto table=find_table(draft_,id);
    if(row>=table.rows) throw std::out_of_range("Row is outside the table");
    if(table.row_heights.empty()) table.row_heights.resize(table.rows);
    table.row_heights[row]=height; validate_table_heights(table);
    if(table_row_height(find_table(draft_,id),row)==height) return;
    table.spans=table_cell_extents(table);
    assign_table(std::move(table));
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
    if(std::all_of(table.row_heights.begin(),table.row_heights.end(),[](const auto& h) { return h==TableRowHeight{}; })) table.row_heights.clear();
    std::sort(table.borders.begin(),table.borders.end(),[](const auto& a,const auto& b) { return std::tie(a.horizontal,a.row,a.column)<std::tie(b.horizontal,b.row,b.column); });
    validate_table_grid(table); validate_table_widths(table); validate_table_heights(table); validate_table_borders(table); validate_table_headers(table);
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
    std::erase_if(draft_.stories.write(),[&](const auto& s) { return s.id!=survivor && selected.contains(s.id); });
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
    table.rows*=rf; table.columns*=cf; table.header_rows*=rf;
    if(rf>1 || cf>1) {
        std::vector<TableBorder> edges;
        for(const auto& edge:table.borders) for(std::size_t n=0;n<(edge.horizontal ? cf : rf);++n)
            edges.push_back({edge.horizontal,edge.row*rf+(edge.horizontal ? 0 : n),edge.column*cf+(edge.horizontal ? n : 0),edge.style});
        table.borders=std::move(edges);
    }
    if(rf>1 && !table.row_heights.empty()) {
        std::vector<TableRowHeight> heights;
        for(auto height:table.row_heights) for(std::size_t r=0;r<rf;++r) {
            auto part=height;
            if(height.rule!=RowHeightRule::automatic) part.value=static_cast<Twips>(height.value/rf+(r<std::size_t(height.value%rf) ? 1 : 0));
            heights.push_back(part);
        }
        table.row_heights=std::move(heights); validate_table_heights(table);
    }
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
// Only ownership/topology moves: text, nested blocks and attachment anchors keep
// their identities. The fresh separator uses ordinary append history mappings.
ObjectId Edit::split_table(ObjectId id,std::size_t row) {
    validate_structure(draft_);
    const auto source=find_table(draft_,id);
    if(!table_split_allowed(source,row)) throw std::invalid_argument("Split requires an interior row without crossing merged cells");
    const auto [parent,index]=table_block(draft_,id);
    auto upper=source,lower=source; lower.id=allocate_id();
    upper.rows=row; lower.rows-=row;
    upper.header_rows=std::min(source.header_rows,row); lower.header_rows=source.header_rows>row ? source.header_rows-row : 0;
    if(!source.row_heights.empty()) {
        upper.row_heights.assign(source.row_heights.begin(),source.row_heights.begin()+static_cast<std::ptrdiff_t>(row));
        lower.row_heights.assign(source.row_heights.begin()+static_cast<std::ptrdiff_t>(row),source.row_heights.end());
    }
    upper.cells.clear(); upper.spans.clear(); lower.cells.clear(); lower.spans.clear();
    upper.borders.clear(); lower.borders.clear();
    for(auto edge:source.borders) {
        if(edge.horizontal ? edge.row<=row : edge.row<row) upper.borders.push_back(edge);
        if(edge.row>=row) { edge.row-=row; lower.borders.push_back(edge); }
    }
    const auto extents=table_cell_extents(source);
    for(std::size_t i=0;i<source.cells.size();++i) {
        auto a=extents[i]; auto& target=a.row<row ? upper : lower;
        if(a.row>=row) { a.row-=row; story(source.cells[i]).owner=lower.id; }
        target.cells.push_back(source.cells[i]); target.spans.push_back(a);
    }
    draft_.tables.push_back(lower); assign_table(std::move(upper)); assign_table(lower);
    const auto separator=append_paragraph(parent,"");
    // A view first registered in the new paragraph undoes to the lower boundary.
    mutations_.back().second=direct_paragraph(draft_,lower.cells.front()); mutations_.back().offset=0;
    auto& blocks=story(parent).blocks; blocks.pop_back();
    blocks.insert(blocks.begin()+static_cast<std::ptrdiff_t>(index+1),{{BlockKind::paragraph,separator},{BlockKind::table,lower.id}});
    return lower.id;
}
// Consume only the validated empty separator. Its removal map provides exact
// late/existing range restoration while all moved cell paragraphs need no map.
void Edit::join_tables(ObjectId id) {
    validate_structure(draft_); const auto next=table_join_candidate(draft_,id);
    if(!next) throw std::invalid_argument("Join requires a compatible adjacent table and an empty unreferenced separator");
    auto first=find_table(draft_,id); const auto second=find_table(draft_,*next);
    const auto [parent,index]=table_block(draft_,id);
    first.spans=table_cell_extents(first); const auto extents=table_cell_extents(second);
    for(std::size_t i=0;i<second.cells.size();++i) {
        auto a=extents[i]; a.row+=first.rows;
        first.cells.push_back(second.cells[i]); first.spans.push_back(a); story(second.cells[i]).owner=id;
    }
    if(!first.row_heights.empty() || !second.row_heights.empty()) {
        first.row_heights.resize(first.rows);
        for(std::size_t row=0;row<second.rows;++row) first.row_heights.push_back(table_row_height(second,row));
    }
    for(auto edge:second.borders) {
        edge.row+=first.rows;
        const bool exists=std::any_of(first.borders.begin(),first.borders.end(),[&](const auto& other) { return other.horizontal==edge.horizontal && other.row==edge.row && other.column==edge.column; });
        if(!exists) first.borders.push_back(edge);
    }
    if(first.header_rows==first.rows) first.header_rows+=second.header_rows;
    first.rows+=second.rows; assign_table(std::move(first));
    auto& blocks=story(parent).blocks;
    if(blocks[index+1].kind==BlockKind::paragraph) {
        const auto separator=blocks[index+1].id;
        const auto fallback=direct_paragraph(draft_,second.cells.front());
        mutations_.push_back({detail::Mutation::remove,separator,fallback,0,0});
        transform_metadata(mutations_.back());
        draft_.paragraphs.erase_if([&](const auto& p) { return p->id==separator; });
        blocks.erase(blocks.begin()+static_cast<std::ptrdiff_t>(index+1));
    }
    blocks.erase(blocks.begin()+static_cast<std::ptrdiff_t>(index+1));
    std::erase_if(draft_.tables.write(),[&](const auto& t) { return t.id==second.id; });
}
} // namespace turjan
