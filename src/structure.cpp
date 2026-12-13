// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/document.h"
#include "document_index.h"
#include "turjan/notes.h"
#include "numbering_internal.h"
#include <algorithm>
#include <limits>
#include <set>
#include <tuple>
#include <unordered_map>
#include <unordered_set>

namespace turjan {

namespace {
// Imported/candidate dimensions must never wrap or divide by zero during lookup.
void check_cell_grid(const Table& table) {
    if(!table.rows || !table.columns || table.rows>std::numeric_limits<std::size_t>::max()/table.columns ||
       (table.spans.empty() ? table.cells.size()!=table.rows*table.columns :
        table.spans.size()!=table.cells.size() || table.rows>64 || table.columns>64))
        throw std::invalid_argument("Invalid rectangular table grid");
}
// Bound multiplication/allocation before copying or accepting imported pixels.
void check_image(std::uint32_t width, std::uint32_t height, std::size_t bytes) {
    const auto pixels = std::uint64_t(width) * height;
    if (!width || !height || width > 8192 || height > 8192 || pixels > 16 * 1024 * 1024 || bytes != pixels * 4)
        throw std::invalid_argument("Image requires 1..8192 dimensions, at most 16M pixels and exact RGBA8 bytes");
}
}

// Keep logical cell lookup separate from storage traversal and ownership editing.
StoryId table_cell_at(const Table& table,std::size_t row,std::size_t column) {
    check_cell_grid(table);
    if(row>=table.rows || column>=table.columns) throw std::out_of_range("Cell position is outside the table");
    if(table.spans.empty()) return table.cells[row*table.columns+column];
    for(std::size_t i=0;i<table.spans.size();++i) {
        const auto& a=table.spans[i];
        if(row>=a.row && row-a.row<a.rows && column>=a.column && column-a.column<a.columns) return table.cells[i];
    }
    throw std::invalid_argument("Table grid has a hole");
}
std::optional<TableCellAddress> table_cell_address(const Table& table,StoryId cell) {
    check_cell_grid(table);
    const auto at=std::find(table.cells.begin(),table.cells.end(),cell);
    if(at==table.cells.end()) return {};
    const auto index=static_cast<std::size_t>(at-table.cells.begin());
    return table.spans.empty() ? TableCellAddress{index/table.columns,index%table.columns} : table.spans[index];
}

// Materialize coordinates without creating new content owners or changing storage.
std::vector<TableCellAddress> table_cell_extents(const Table& table) {
    check_cell_grid(table);
    if(!table.spans.empty()) return table.spans;
    std::vector<TableCellAddress> result; result.reserve(table.cells.size());
    for(std::size_t n=0;n<table.cells.size();++n) result.push_back({n/table.columns,n%table.columns});
    return result;
}
// Validate coverage once at the publication/import boundary, not on every point hit.
void validate_table_grid(const Table& table) {
    check_cell_grid(table);
    std::unordered_set<StoryId> owners;
    for(auto cell:table.cells) if(!cell || !owners.insert(cell).second) throw std::invalid_argument("Cell story is reused or reserved");
    if(table.spans.empty()) return;
    std::vector<bool> covered(table.rows*table.columns,false);
    std::size_t previous=0;
    for(std::size_t i=0;i<table.spans.size();++i) {
        const auto& a=table.spans[i];
        if(!a.rows || !a.columns || a.row>=table.rows || a.column>=table.columns || a.rows>table.rows-a.row || a.columns>table.columns-a.column)
            throw std::invalid_argument("Invalid table cell span");
        const auto anchor=a.row*table.columns+a.column;
        if(i && anchor<=previous) throw std::invalid_argument("Cell owners must follow grid anchor order");
        previous=anchor;
        for(auto r=a.row;r<a.row+a.rows;++r) for(auto c=a.column;c<a.column+a.columns;++c) {
            if(covered[r*table.columns+c]) throw std::invalid_argument("Overlapping table cell spans");
            covered[r*table.columns+c]=true;
        }
    }
    if(std::find(covered.begin(),covered.end(),false)!=covered.end()) throw std::invalid_argument("Table grid has a hole");
}
// Selection closure includes complete cells even when its endpoints cut a span.
TableCellAddress table_rectangle(const Table& table,TableCellAddress box) {
    check_cell_grid(table);
    if(!box.rows || !box.columns || box.row>=table.rows || box.column>=table.columns || box.rows>table.rows-box.row || box.columns>table.columns-box.column)
        throw std::out_of_range("Selection rectangle is outside the table");
    const auto extents=table_cell_extents(table);
    for(;;) {
        const auto before=box;
        for(const auto& a:extents) {
            if(a.row>=box.row+box.rows || box.row>=a.row+a.rows || a.column>=box.column+box.columns || box.column>=a.column+a.columns) continue;
            const auto bottom=std::max(box.row+box.rows,a.row+a.rows),right=std::max(box.column+box.columns,a.column+a.columns);
            box.row=std::min(box.row,a.row); box.column=std::min(box.column,a.column);
            box.rows=bottom-box.row; box.columns=right-box.column;
        }
        if(box==before) return box;
    }
}

// Validate before allocation and copy so decoder/caller buffers never become
// mutable aliases of authored pixels retained by snapshots or history.
ImageData::ImageData(std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgba)
    : width_(width), height_(height) {
    check_image(width, height, rgba.size());
    rgba_.assign(rgba.begin(), rgba.end());
}

void validate_cell_shading(const CellShading& value) {
    if(value.background>0x1000000 || value.foreground>0x1000000 || static_cast<unsigned>(value.pattern)>static_cast<unsigned>(ShadingPattern::percent_75))
        throw std::invalid_argument("Invalid cell shading");
}
void validate_cell_border(const CellBorder& value) {
    if(static_cast<unsigned>(value.line)>static_cast<unsigned>(BorderLine::double_line) || value.width<0 || value.width>1440 ||
       (value.line!=BorderLine::none && value.width==0) || value.color>0x1000000) throw std::invalid_argument("Invalid table border");
}
// Unique shared segments are independent of spanning story ownership.
void validate_table_borders(const Table& table) {
    std::set<std::tuple<bool,std::size_t,std::size_t>> seen;
    for(const auto& edge:table.borders) {
        validate_cell_border(edge.style);
        if(edge.horizontal ? edge.row>table.rows || edge.column>=table.columns : edge.row>=table.rows || edge.column>table.columns)
            throw std::invalid_argument("Table border is outside the grid");
        if(!seen.emplace(edge.horizontal,edge.row,edge.column).second) throw std::invalid_argument("Duplicate shared table border");
    }
}
// A prefix is representable without splitting a merged owning story in two.
void validate_table_headers(const Table& table) {
    if(table.header_rows>table.rows) throw std::invalid_argument("Header row count exceeds table rows");
    if(!table.header_rows) return;
    for(const auto& cell:table_cell_extents(table))
        if(cell.row<table.header_rows && cell.row+cell.rows>table.header_rows) throw std::invalid_argument("A merged cell crosses the header boundary");
}
void validate_cell_margins(const CellMargins& margins) {
    for(auto value:{margins.top,margins.right,margins.bottom,margins.left})
        if(value<0 || value>144000) throw std::invalid_argument("Cell margins must be between zero and 144000 twips");
}

// Keep all consumers on the same inheritance boundary, including validation.
CellMargins cell_margins(const Table& table,const Story& cell) {
    if(cell.kind!=StoryKind::table_cell || cell.owner!=table.id) throw std::invalid_argument("Margins require a cell owned by this table");
    return cell.cell_options.inherit_margins ? table.properties.cell_margins : cell.margins;
}

// Metadata is bounded UTF-8, separate from paragraph text and table geometry.
void validate_table_properties(const TableProperties& value) {
    if(value.placement) {
        const auto& p=*value.placement;
        for(auto v:{p.x,p.y,p.distance_left,p.distance_top,p.distance_right,p.distance_bottom})
            if(v<0 || v>144000) throw std::invalid_argument("Invalid floating table position/distance");
    }
    validate_cell_margins(value.cell_margins);
    if(value.alignment!=TableAlignment::left && value.alignment!=TableAlignment::center && value.alignment!=TableAlignment::right)
        throw std::invalid_argument("Invalid table alignment");
    if(static_cast<unsigned>(value.style)>static_cast<unsigned>(TableStyle::green)) throw std::invalid_argument("Invalid table style");
    if(value.relative_width<0 || value.relative_width>10000) throw std::invalid_argument("Relative table width must be zero or 0.01 to 100 percent");
    if(value.left_indent<0 || value.title.size()>4096 || value.description.size()>65536 || value.title.find('\n')!=std::string::npos)
        throw std::invalid_argument("Invalid table properties");
    (void)grapheme_boundaries(value.title); (void)grapheme_boundaries(value.description);
}

// Keep width checks independent of ownership so a candidate can reject before
// touching the transaction draft. Empty preserves the historical automatic model.
void validate_table_widths(const Table& table) {
    if(table.column_widths.empty()) return;
    if(table.column_widths.size()!=table.columns) throw std::invalid_argument("Table width count must match columns");
    std::int64_t total=0;
    for(auto width : table.column_widths) {
        if(width<=0) throw std::invalid_argument("Table column width must be positive");
        total+=width;
    }
    if(total>std::numeric_limits<Twips>::max()) throw std::invalid_argument("Table width exceeds the supported range");
}

// Row dimensions are independent of text and grid ownership. Bound totals before
// layout; an empty vector preserves the original automatic checkpoint profile.
void validate_table_heights(const Table& table) {
    if(table.row_heights.empty()) return;
    if(table.row_heights.size()!=table.rows) throw std::invalid_argument("Table height count must match rows");
    std::int64_t total=0;
    for(const auto& height:table.row_heights) {
        if(height.rule!=RowHeightRule::automatic && height.rule!=RowHeightRule::minimum && height.rule!=RowHeightRule::exact)
            throw std::invalid_argument("Invalid row height rule");
        if(height.rule==RowHeightRule::automatic ? height.value!=0 : height.value<=0)
            throw std::invalid_argument("Row height must be positive, or zero for automatic");
        total+=height.value;
    }
    if(total>std::numeric_limits<Twips>::max()) throw std::invalid_argument("Table height exceeds the supported range");
}
TableRowHeight table_row_height(const Table& table,std::size_t row) {
    if(row>=table.rows) throw std::out_of_range("Row is outside the table");
    return table.row_heights.empty() ? TableRowHeight{} : table.row_heights.at(row);
}

const Story& find_story(const DocumentState& state, StoryId id) {
    if(const auto* index=detail::document_index(state)) {const auto at=index->stories.find(id);if(at!=index->stories.end()) return state.stories[at->second];throw std::out_of_range("Unknown story id");}
    for (const auto& story : state.stories) if (story.id == id) return story;
    throw std::out_of_range("Unknown story id");
}
const Table& find_table(const DocumentState& state, ObjectId id) {
    if(const auto* index=detail::document_index(state)) {const auto at=index->tables.find(id);if(at!=index->tables.end()) return state.tables[at->second];throw std::out_of_range("Unknown table id");}
    for (const auto& table : state.tables) if (table.id == id) return table;
    throw std::out_of_range("Unknown table id");
}
const AnchoredObject& find_object(const DocumentState& state, ObjectId id) {
    if(const auto* index=detail::document_index(state)) {const auto at=index->objects.find(id);if(at!=index->objects.end()) return state.objects[at->second];throw std::out_of_range("Unknown anchored object id");}
    for (const auto& object : state.objects) if (object.id == id) return object;
    throw std::out_of_range("Unknown anchored object id");
}

// Reuse ordinary Unicode segmentation on either side of managed object atoms.
// A literal U+FFFC without ownership retains its normal Unicode behavior.
std::vector<std::size_t> editing_boundaries(const DocumentState& state,ObjectId id) {
    const auto& text=find_paragraph(state,id).text;
    std::unordered_set<ObjectId> anchors;
    for(const auto& object:state.objects) if(object.inline_reference) anchors.insert(object.anchor);
    if(anchors.empty() && std::none_of(state.fields.begin(),state.fields.end(),[&](const auto& f) {return f.inline_value && f.at.position.paragraph==id;})) return grapheme_boundaries(text);
    std::vector<std::size_t> slots;
    for(const auto& bookmark:state.bookmarks)
        if(anchors.contains(bookmark.id) && bookmark.range.first.position.paragraph==id) slots.push_back(bookmark.range.first.position.byte_offset);
    for(const auto& field:state.fields) if(field.inline_value && field.at.position.paragraph==id) slots.push_back(field.at.position.byte_offset);
    if(slots.empty()) return grapheme_boundaries(text);
    std::sort(slots.begin(),slots.end());
    std::vector<std::size_t> result;
    std::size_t from=0;
    auto segment=[&](std::size_t end) {
        for(auto offset:grapheme_boundaries(std::string_view(text).substr(from,end-from)))
            if(result.empty() || result.back()!=from+offset) result.push_back(from+offset);
    };
    for(auto at:slots) {
        if(at<from || at>text.size() || std::string_view(text).substr(at,note_reference_character.size())!=note_reference_character)
            throw std::invalid_argument("Inline note slot is missing or overlapping");
        segment(at);
        from=at+note_reference_character.size();
        result.push_back(from);
    }
    segment(text.size());
    return result;
}
const Paragraph& find_paragraph(const DocumentState& state, ObjectId id) {
    if(const auto* index=detail::document_index(state)) {const auto at=index->paragraphs.find(id);if(at!=index->paragraphs.end()) return *state.paragraphs[at->second];throw std::out_of_range("Unknown paragraph id");}
    for (const auto& paragraph : state.paragraphs) if (paragraph->id == id) return *paragraph;
    throw std::out_of_range("Unknown paragraph id");
}

// Paragraph storage is a registry; only a story's blocks define document order.
StoryId paragraph_story(const DocumentState& state, ObjectId paragraph) {
    if(const auto* index=detail::document_index(state)) {const auto at=index->membership.find(paragraph);if(at!=index->membership.end()) return at->second;throw std::out_of_range("Paragraph has no owning story");}
    for (const auto& story : state.stories)
        for (const auto& block : story.blocks)
            if (block.kind == BlockKind::paragraph && block.id == paragraph) return story.id;
    throw std::out_of_range("Paragraph has no owning story");
}

namespace {
void require(bool condition, const char* message) {
    if (!condition) throw std::invalid_argument(message);
}

// Build local indexes once per validation. No mutable index is shared with workers
// or snapshots, so transaction rollback cannot leave a stale lookup cache.
void validate(const DocumentState& state) {
    std::unordered_set<ObjectId> ids;
    auto unique = [&](ObjectId id) {
        require(id != 0 && ids.insert(id).second, "Duplicate or reserved document object id");
    };
    std::unordered_map<ObjectId, const Paragraph*> paragraphs;
    std::unordered_map<StoryId, const Story*> stories;
    std::unordered_map<ObjectId, const Table*> tables;
    std::unordered_map<ObjectId, const AnchoredObject*> objects;
    std::unordered_map<ObjectId, const Bookmark*> bookmarks;
    std::unordered_map<ObjectId, StoryId> membership;
    std::unordered_map<ObjectId, StoryId> table_parent;
    for(const auto& index:state.indexes) unique(index.id);
    for (const auto& style : state.styles) unique(style.id);
    for (const auto& list : state.lists) unique(list.id);
    detail::validate_numbering(state);
    validate_note_settings(state.notes);
    for (const auto& p : state.paragraphs) {
        require(bool(p), "Null paragraph allocation");
        validate_hyperlink_spans(*p);
        unique(p->id);
        paragraphs.emplace(p->id, p.get());
    }
    for (const auto& s : state.stories) {
        if(s.control) {require(s.kind==StoryKind::table_cell && s.control->kind==ControlKind::text,"Invalid cell control ownership/type");validate_content_control(*s.control);}
        require(static_cast<unsigned>(s.kind)<=static_cast<unsigned>(StoryKind::footer),"Unknown story kind");
        require(s.kind==StoryKind::table_cell || s.cell_options==CellOptions{},"Only table cells have cell options");
        validate_cell_margins(s.margins); validate_cell_shading(s.shading);
        require(static_cast<unsigned>(s.text_direction)<=2,"Invalid cell text direction");
        require(s.kind==StoryKind::table_cell || s.text_direction==CellTextDirection::horizontal,"Only table cells have text direction");
        require(s.kind==StoryKind::table_cell || s.shading==CellShading{},"Only table cells have shading");
        require(s.kind==StoryKind::table_cell || s.margins==CellMargins{},"Only table cells have custom margins");
        require(s.vertical_alignment==CellVerticalAlignment::top || s.vertical_alignment==CellVerticalAlignment::center || s.vertical_alignment==CellVerticalAlignment::bottom,"Invalid cell vertical alignment");
        require(s.kind==StoryKind::table_cell || s.vertical_alignment==CellVerticalAlignment::top,"Only table cells have vertical alignment");
        if (s.id != body_story) unique(s.id);
        require(stories.emplace(s.id, &s).second, "Duplicate root story");
        if (s.id == body_story)
            require(s.kind == StoryKind::body && s.owner == 0, "Invalid body story");
        else require(s.kind != StoryKind::body && s.owner != 0, "Invalid child story");
        bool has_paragraph = false;
        for (const auto& block : s.blocks) {
            if (block.kind == BlockKind::paragraph) {
                has_paragraph = true;
                require(paragraphs.contains(block.id), "Unknown story paragraph");
                require(membership.emplace(block.id, s.id).second, "Paragraph belongs to multiple blocks");
            } else {
                require(block.kind == BlockKind::table, "Unknown block kind");
                require(table_parent.emplace(block.id, s.id).second, "Table belongs to multiple blocks");
            }
        }
        require(has_paragraph, "Every story needs a direct paragraph");
    }
    require(stories.contains(body_story) && membership.size() == paragraphs.size(), "Incomplete paragraph ownership");
    for (const auto& table : state.tables) {
        unique(table.id);
        require(table_parent.contains(table.id), "Orphan table");
        require(table.rows && table.columns && table.rows <= std::numeric_limits<std::size_t>::max() / table.columns,
                "Invalid table dimensions");
        validate_table_grid(table);
        validate_table_widths(table); validate_table_heights(table); validate_table_borders(table); validate_table_headers(table);
        validate_table_properties(table.properties);
        if(table.properties.placement) require(table_parent.at(table.id)==body_story,"Floating tables require a body block");
        if(!table.column_widths.empty() && !table.properties.relative_width) {
            const auto extents=table_cell_extents(table);
            for(std::size_t n=0;n<table.cells.size();++n) {
                require(stories.contains(table.cells[n]),"Unknown table cell");
                const auto m=cell_margins(table,*stories.at(table.cells[n])); std::int64_t width=0;
                for(auto c=extents[n].column;c<extents[n].column+extents[n].columns;++c) width+=table.column_widths[c];
                require(width>m.left+m.right,"Table cell width must exceed its margins");
            }
        }
        tables.emplace(table.id, &table);
    }
    require(tables.size() == table_parent.size(), "Unknown table block");
    std::unordered_map<ObjectId,std::size_t> anchor_users;
    for (const auto& object : state.objects) {
        unique(object.id);
        objects.emplace(object.id, &object);
        ++anchor_users[object.anchor];
    }
    auto anchor = [&](Anchor a) {
        const auto& text = paragraphs.at(a.position.paragraph)->text;
        require(a.position.byte_offset <= text.size(), "Anchor exceeds paragraph");
        require(a.position.byte_offset == text.size() ||
                (static_cast<unsigned char>(text[a.position.byte_offset]) & 0xC0) != 0x80, "Anchor splits UTF-8");
        require(a.affinity == Affinity::before || a.affinity == Affinity::after, "Invalid affinity");
    };
    for (const auto& bookmark : state.bookmarks) {
        unique(bookmark.id);
        anchor(bookmark.range.first);
        anchor(bookmark.range.last);
        require(membership.at(bookmark.range.first.position.paragraph) ==
                membership.at(bookmark.range.last.position.paragraph), "Bookmark crosses stories");
        bookmarks.emplace(bookmark.id, &bookmark);
    }
    for (const auto& field : state.fields) {
        unique(field.id);
        anchor(field.at);
        if(field.control) {
            require(field.inline_value && field.kind==FieldKind::cached && field.property.empty(),"Invalid scalar control ownership/type");validate_content_control(*field.control);
            require((field.control->kind==ControlKind::date)==field.date.has_value(),"Date-control metadata mismatch");
        }
    }
    std::unordered_map<StoryId, StoryId> parent;
    std::unordered_set<StoryId> children;
    for (const auto& table : state.tables) {
        for (auto cell : table.cells) {
            const auto* story = stories.at(cell);
            require(story->kind == StoryKind::table_cell && story->owner == table.id, "Invalid table-cell owner");
            require(children.insert(cell).second, "Cell story is reused");
            parent.emplace(cell, table_parent.at(table.id));
        }
    }
    require(state.header_distance>=0 && (state.header==body_story && state.first_header==body_story || state.header_distance<state.page.height),"Invalid header distance");
    for(auto id:{state.header,state.first_header}) if(id!=body_story) require(stories.contains(id) && stories.at(id)->kind==StoryKind::header,"Missing default header");
    for(const auto& source:state.stories) if(source.kind==StoryKind::header) {
        const auto* header=&source;
        require(header->kind==StoryKind::header && header->owner==header->id,"Invalid default header owner");
        require(children.insert(header->id).second,"Header story is reused");parent.emplace(header->id,body_story);
    }
    for(const auto& footer:state.stories) if(footer.kind==StoryKind::footer) {
        require(footer.owner==footer.id,"Invalid footer owner");
        require(children.insert(footer.id).second,"Footer story is reused");parent.emplace(footer.id,body_story);
    }
    auto section=[&](const SectionProperties& value) {
        validate_page(value.page);
        require(value.footer_distance>=0 && value.footer_distance<value.page.height,"Invalid footer distance");
        require(value.header_distance>=0 && value.header_distance<value.page.height,"Invalid section header distance");
        for(auto id:{value.header,value.first_header,value.even_header}) if(id!=body_story)
            require(stories.contains(id) && stories.at(id)->kind==StoryKind::header,"Missing section header");
        require(static_cast<unsigned>(value.start)<=3 && value.page_start<=1000000000,"Invalid section start");
        for(auto id:{value.footer,value.first_footer,value.even_footer}) if(id!=body_story)
            require(stories.contains(id) && stories.at(id)->kind==StoryKind::footer,"Missing section footer");
    };
    if(state.final_section) section(*state.final_section);
    for(const auto& p:state.paragraphs) if(p->section_end) {
        require(paragraph_story(state,p->id)==body_story,"Section break outside body");section(*p->section_end);
    }
    std::set<ObjectId> indexes;
    using IndexPoint=std::pair<std::size_t,std::size_t>;
    std::vector<std::pair<IndexPoint,IndexPoint>> index_ranges;
    for(const auto& index:state.indexes) {
        require(index.id && indexes.insert(index.id).second && bookmarks.contains(index.extent),"Invalid contents index identity/range");
        require(!paragraphs.contains(index.id) && !stories.contains(index.id) && !tables.contains(index.id) && !bookmarks.contains(index.id),"Contents index identity reused");
        const auto& range=bookmarks.at(index.extent)->range;
        require(paragraph_story(state,range.first.position.paragraph)==body_story && paragraph_story(state,range.last.position.paragraph)==body_story,"Contents index outside body");
        const auto first=index.instruction.find_first_not_of(" \t\n");require(first!=std::string::npos && index.instruction.substr(first,3)=="TOC" &&
            (first+3==index.instruction.size() || std::string_view(" \t\n").find(index.instruction[first+3])!=std::string_view::npos),"Invalid contents instruction");grapheme_boundaries(index.instruction);
        const auto& body=find_story(state,body_story).blocks;
        auto point=[&](Position at) {const auto block=std::find(body.begin(),body.end(),Block{BlockKind::paragraph,at.paragraph});return IndexPoint{static_cast<std::size_t>(block-body.begin()),at.byte_offset};};
        const auto start=point(range.first.position),end=point(range.last.position);require(start<=end,"Reversed contents range");
        for(const auto& previous:index_ranges) require(end<=previous.first || start>=previous.second,"Overlapping contents ranges");
        index_ranges.push_back({start,end});
    }
    std::unordered_map<StoryId, std::size_t> frame_counts;
    for(const auto& [name,value]:state.properties) {
        require(!name.empty(),"Empty custom property name");grapheme_boundaries(name);grapheme_boundaries(value);
    }
    std::set<std::pair<ParagraphId,std::size_t>> inline_positions;
    for(const auto& field:state.fields) if(field.inline_value) {
        require(field.kind==FieldKind::page || field.kind==FieldKind::num_pages || field.kind==FieldKind::cached || field.kind==FieldKind::bookmark_page,"Unsupported inline field kind");
        require(field.at.affinity==Affinity::after && !field.instruction.empty(),"Invalid inline field instruction/affinity");
        const auto at=field.at.position;require(std::string_view(paragraphs.at(at.paragraph)->text).substr(at.byte_offset,note_reference_character.size())==note_reference_character,"Inline field slot is missing");
        require(inline_positions.emplace(at.paragraph,at.byte_offset).second,"Inline source slot is reused");
        grapheme_boundaries(field.instruction);grapheme_boundaries(field.cached);grapheme_boundaries(field.property);
        if(field.control) {require(field.kind==FieldKind::cached,"Scalar control requires cached field");validate_content_control(*field.control);}
        if(field.date) {
            require(field.kind==FieldKind::cached,"Date control requires a cached field");
            for(const auto& text:{field.date->iso,field.date->format,field.date->language,field.date->calendar,field.date->mapping}) grapheme_boundaries(text);
        }
    }
    for (const auto& object : state.objects) {
        if(object.note_marker) {
            require(object.inline_reference && (object.kind==AnchoredKind::footnote || object.kind==AnchoredKind::endnote),"Only a managed note owns marker formatting");
            ParagraphStyle marker;marker.character=object.note_marker->style;validate_style(marker);
            grapheme_boundaries(marker.character.family); // Apply canonical UTF-8/NUL/CR validation to marker-only names too.
        }
        const auto* at = bookmarks.at(object.anchor);
        const auto a = at->range.first.position;
        const auto b = at->range.last.position;
        require(a.paragraph == b.paragraph && a.byte_offset == b.byte_offset &&
                at->range.first.affinity == at->range.last.affinity, "Object anchor must remain collapsed");
        if(object.inline_reference) {
            require(object.kind==AnchoredKind::footnote || object.kind==AnchoredKind::endnote || (object.kind==AnchoredKind::image && (object.image || !object.external_image.empty())) || (object.kind==AnchoredKind::math && object.math),"Inline reference requires an owned note/image");
            require(at->range.first.affinity==Affinity::after && anchor_users.at(object.anchor)==1,"Inline reference anchor must be exclusive and move after insertion");
            const auto& text=paragraphs.at(a.paragraph)->text;
            require(std::string_view(text).substr(a.byte_offset,note_reference_character.size())==note_reference_character,"Inline reference slot is missing");
            require(inline_positions.emplace(a.paragraph,a.byte_offset).second,"Inline reference slot is reused");
            const auto kind=stories.at(membership.at(a.paragraph))->kind;
            require(object.kind==AnchoredKind::image || object.kind==AnchoredKind::math || kind==StoryKind::body || kind==StoryKind::table_cell,"Inline note reference requires body/cell text");
        }
        require(object.geometry.width > 0 && object.geometry.height > 0, "Invalid frame dimensions");
        require(object.geometry.wrap == Wrap::none || object.geometry.wrap == Wrap::square, "Unknown wrap policy");
        require(object.geometry.rotation>=-21600000 && object.geometry.rotation<=21600000,"Invalid frame rotation");
        require(object.kind==AnchoredKind::image || object.geometry.rotation==0,"Text frame rotation is not supported");
        const auto& g=object.geometry;
        require(!(g.relative_to_margin && g.relative_to_page),"Conflicting frame coordinate origins");
        require((!g.relative_to_margin && !g.flip_horizontal) || object.kind==AnchoredKind::text_box,"Margin origin/reflection requires a text frame");
        require(g.inset_left>=0 && g.inset_top>=0 && g.inset_right>=0 && g.inset_bottom>=0 && g.wrap_left>=0 && g.wrap_top>=0 && g.wrap_right>=0 && g.wrap_bottom>=0,"Negative frame padding");
        require(std::int64_t(g.inset_left)+g.inset_right<g.width && std::int64_t(g.inset_top)+g.inset_bottom<g.height,"Frame padding consumes its content");
        require(g.background<=0x1000000,"Invalid frame background");
        require(g.border.line==BorderLine::none || (g.border.line==BorderLine::solid && g.border.width>0 && g.border.width<=2000 && g.border.color<=0x1000000),"Invalid frame outline");
        grapheme_boundaries(object.title);grapheme_boundaries(object.description);
        grapheme_boundaries(object.external_image);
        require(object.external_image.size()<=8192 && object.external_image.find_first_of("\r\n\t")==std::string::npos && object.external_image.find('\0')==std::string::npos,"Invalid external image URI");
        require(object.external_image.empty() || (object.kind==AnchoredKind::image && !object.image),"External image URI requires an image without pixels");
        require(object.kind==AnchoredKind::image || (object.title.empty() && object.description.empty()),"Image metadata belongs to images only");
        if(object.kind==AnchoredKind::math) {
            require(object.inline_reference && object.math && !object.image && !object.next_frame && object.content==body_story,"Invalid math ownership");
            require(!object.geometry.relative_to_page && object.geometry.wrap==Wrap::none,"Math has floating placement");validate_math(*object.math);continue;
        }
        require(!object.math,"Math payload belongs to a math object only");
        if (object.kind == AnchoredKind::image) {
            require(object.content == body_story && object.next_frame == 0, "Image cannot own text/flow");
            if(object.inline_reference) require(!object.geometry.relative_to_page && object.geometry.x==0 && object.geometry.y==0 && object.geometry.wrap==Wrap::none && object.geometry.z_order==0,"Inline image has floating placement");
            if (object.image) check_image(object.image->width(), object.image->height(), object.image->pixels().size());
            continue;
        }
        require(!object.image, "Only an image object can own image pixels");
        const auto* story = stories.at(object.content);
        if (object.kind == AnchoredKind::footnote || object.kind == AnchoredKind::endnote) {
            const auto role=object.kind==AnchoredKind::footnote ? StoryKind::footnote : StoryKind::endnote;
            require(story->kind == role && story->owner == object.id && object.next_frame == 0,
                    "Invalid note story");
            require(children.insert(story->id).second, "Note story is reused");
            parent.emplace(story->id, membership.at(a.paragraph));
        } else {
            require(object.kind == AnchoredKind::text_box && story->kind == StoryKind::text_box, "Invalid text-box story");
            ++frame_counts[story->id];
            if (story->owner == object.id) {
                require(children.insert(story->id).second, "Text-box story is reused");
                parent.emplace(story->id, membership.at(a.paragraph));
            }
            // A later frame may be attached elsewhere but never inside its own
            // descendant content; include that relationship in cycle checks below.
            auto ancestor = membership.at(a.paragraph);
            require(ancestor != story->id, "Text frame is anchored inside its own story");
        }
    }
    require(children.size() + 1 == stories.size(), "Orphan child story");
    for (const auto& s : state.stories) {
        std::unordered_set<StoryId> seen;
        auto current = s.id;
        while (current != body_story) {
            require(seen.insert(current).second, "Cyclic story ownership");
            current = parent.at(current);
        }
        if (s.kind != StoryKind::text_box) continue;
        std::unordered_set<ObjectId> frames;
        auto frame = s.owner;
        while (frame != 0) {
            require(frames.insert(frame).second, "Cyclic linked text boxes");
            const auto* object = objects.at(frame);
            require(object->kind == AnchoredKind::text_box && object->content == s.id, "Flow crosses stories");
            auto attached = membership.at(bookmarks.at(object->anchor)->range.first.position.paragraph);
            std::unordered_set<StoryId> attachments;
            while (attached != body_story) {
                require(attachments.insert(attached).second, "Cyclic attachment ancestry");
                require(attached != s.id, "Frame attached inside descendant content");
                attached = parent.at(attached);
            }
            frame = object->next_frame;
        }
        require(frames.size() == frame_counts.at(s.id), "Disconnected text-box flow");
    }
}
}

// Malformed references are validation failures; lookup APIs retain out_of_range
// for ordinary missing-ID queries, rather than conflating the two contracts.
void validate_structure(const DocumentState& state) {
    if(state.font_alternates.size()>1024) throw std::invalid_argument("Too many alternate font families");
    for(const auto& [family,alternative]:state.font_alternates) {
        for(const auto& name:{family,alternative}) {
            grapheme_boundaries(name);
            if(name.empty() || name.size()>256 || name.find_first_of("\r\n\t")!=std::string::npos || name.find('\0')!=std::string::npos) throw std::invalid_argument("Invalid alternate font family name");
        }
        std::set<std::string> seen;auto next=family;
        while(state.font_alternates.contains(next)) {
            if(seen.size()>=64 || !seen.insert(next).second) throw std::invalid_argument("Cyclic or excessive alternate font chain");
            next=state.font_alternates.at(next);
        }
    }
    try { validate(state); }
    catch (const std::out_of_range&) { throw std::invalid_argument("Structure references a missing object"); }
}

// Bound metadata size independently from document text; all strings are inert
// UTF-8 data and only dropdown controls may carry a choice library.
void validate_content_control(const ContentControl& control) {
    if(static_cast<unsigned>(control.kind)>2 || control.items.size()>256 || (control.kind!=ControlKind::dropdown && !control.items.empty()))
        throw std::invalid_argument("Invalid content-control kind or choices");
    grapheme_boundaries(control.name);grapheme_boundaries(control.tag);
    for(const auto& item:control.items) {grapheme_boundaries(item.display);grapheme_boundaries(item.value);}
}
} // namespace turjan
