// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/document.h"
#include <algorithm>
#include <limits>
#include <unordered_set>

namespace turjan {
namespace {
void check_geometry(const FrameGeometry& geometry) {
    if (geometry.width <= 0 || geometry.height <= 0)
        throw std::invalid_argument("Frame dimensions must be positive");
    if (geometry.wrap != Wrap::none && geometry.wrap != Wrap::square)
        throw std::invalid_argument("Unknown frame wrap policy");
}

// Objects attach to a stable collapsed authored bookmark, not a copied byte offset.
void check_object_anchor(const DocumentState& state, BookmarkId id) {
    for (const auto& b : state.bookmarks) {
        if (b.id != id) continue;
        const auto a = b.range.first.position;
        const auto z = b.range.last.position;
        if (a.paragraph != z.paragraph || a.byte_offset != z.byte_offset || b.range.first.affinity != b.range.last.affinity)
            throw std::invalid_argument("Object anchor must be a collapsed bookmark");
        return;
    }
    throw std::out_of_range("Unknown object anchor");
}
}

Story& Edit::story(StoryId id) {
    for (auto& value : draft_.stories) if (value.id == id) return value;
    throw std::out_of_range("Unknown story id");
}

// Stable paragraph IDs locate an ordered block, never the registry's next entry.
std::pair<StoryId, std::size_t> Edit::paragraph_block(ParagraphId id) const {
    for (const auto& value : draft_.stories)
        for (std::size_t i = 0; i < value.blocks.size(); ++i)
            if (value.blocks[i].kind == BlockKind::paragraph && value.blocks[i].id == id)
                return {value.id, i};
    throw std::out_of_range("Paragraph has no owning story");
}

// Build cells and their initial paragraphs in the private draft. A failed batch
// publishes none of these values; consumed identities are deliberately not reused.
ObjectId Edit::insert_table(StoryId parent, std::size_t before, std::size_t rows, std::size_t columns) {
    validate_structure(draft_);
    if (before > story(parent).blocks.size()) throw std::out_of_range("Table block position exceeds story");
    if (!rows || !columns || rows > std::numeric_limits<std::size_t>::max() / columns)
        throw std::invalid_argument("Invalid table dimensions");
    const auto count = rows * columns;
    Position fallback{1, 0};
    const auto parent_blocks = story(parent).blocks;
    bool preceding = false;
    for (std::size_t i = 0; i < before; ++i) if (parent_blocks[i].kind == BlockKind::paragraph) {
        fallback = {parent_blocks[i].id, find_paragraph(draft_, parent_blocks[i].id).text.size()}; preceding = true;
    }
    if (!preceding) for (auto i = before; i < parent_blocks.size(); ++i) if (parent_blocks[i].kind == BlockKind::paragraph) {
        fallback = {parent_blocks[i].id, 0}; break;
    }
    Table table{allocate_id(), rows, columns, {}};
    table.cells.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        const auto cell = allocate_id();
        draft_.stories.push_back({cell, StoryKind::table_cell, table.id, {}});
        append_paragraph(cell, "");
        // Carets registered in a cell after insertion must undo to the table's
        // parent insertion boundary, rather than the generic body-start fallback.
        mutations_.back().second = fallback.paragraph;
        mutations_.back().offset = fallback.byte_offset;
        table.cells.push_back(cell);
    }
    const auto id = table.id;
    draft_.tables.push_back(std::move(table));
    auto& blocks = story(parent).blocks;
    blocks.insert(blocks.begin() + static_cast<std::ptrdiff_t>(before), {BlockKind::table, id});
    changed_ = true;
    return id;
}

void Edit::insert_table_row(ObjectId id, std::size_t before) { insert_table_band(id, before, true); }
void Edit::insert_table_column(ObjectId id, std::size_t before) { insert_table_band(id, before, false); }

// Extend the row-major cell registry without replacing surviving stories/text.
// New cell append maps retain a neighboring cell boundary for late-handle undo.
void Edit::insert_table_band(ObjectId id, std::size_t before, bool row) {
    validate_structure(draft_);
    const auto original = find_table(draft_, id);
    if (before > (row ? original.rows : original.columns)) throw std::out_of_range("Table insertion index exceeds dimension");
    if (original.rows > 64 || original.columns > 64 || (row ? original.rows : original.columns) == 64)
        throw std::invalid_argument("Editable table dimensions cannot exceed 64");
    const auto rows = original.rows + (row ? 1 : 0), columns = original.columns + (row ? 0 : 1);
    auto widths=original.column_widths;
    if(!row && !widths.empty()) widths.insert(widths.begin()+static_cast<std::ptrdiff_t>(before),widths[std::min(before,original.columns-1)]);
    auto candidate=original; candidate.columns=columns; candidate.column_widths=widths; validate_table_widths(candidate);
    std::vector<StoryId> cells;
    cells.reserve(rows * columns);
    for (std::size_t r = 0; r < rows; ++r) for (std::size_t c = 0; c < columns; ++c) {
        const bool inserted = row ? r == before : c == before;
        if (!inserted) {
            const auto old_row = r - (row && r > before ? 1 : 0);
            const auto old_column = c - (!row && c > before ? 1 : 0);
            cells.push_back(original.cells[old_row * original.columns + old_column]);
            continue;
        }
        const auto near_row = row ? std::min(before, original.rows - 1) : r;
        const auto near_column = row ? c : std::min(before, original.columns - 1);
        const auto& blocks = find_story(draft_, original.cells[near_row * original.columns + near_column]).blocks;
        const auto neighbor = std::find_if(blocks.begin(), blocks.end(), [](const auto& block) { return block.kind == BlockKind::paragraph; })->id;
        auto style = find_paragraph(draft_, neighbor).style;
        style.layout.page_break_before = false;
        const auto cell = allocate_id();
        draft_.stories.push_back({cell, StoryKind::table_cell, id, {}});
        const auto paragraph = append_paragraph(cell, "");
        mutations_.back().second = neighbor; mutations_.back().offset = 0;
        const auto definition = find_paragraph(draft_, neighbor).style_definition;
        if (definition) apply_named_style(paragraph, definition);
        set_style(paragraph, style);
        cells.push_back(cell);
    }
    for (auto& table : draft_.tables) if (table.id == id) {
        table.rows = rows; table.columns = columns; table.cells = std::move(cells); table.column_widths=std::move(widths); break;
    }
    changed_ = true;
}

// Widths are authored table values, not viewport pixels. Reject a private
// candidate before assignment; history and immutable snapshots own the result.
void Edit::set_table_column_widths(ObjectId id, const std::vector<Twips>& widths) {
    auto candidate=find_table(draft_,id);
    candidate.column_widths=widths;
    validate_table_widths(candidate);
    for(auto& table : draft_.tables) if(table.id==id) {
        if(table.column_widths==widths) return;
        table.column_widths=widths; changed_=true; return;
    }
}

// Properties are canonical authored values; Cancel belongs to the host draft.
void Edit::set_table_properties(ObjectId id,const TableProperties& properties) {
    (void)find_table(draft_,id); validate_table_properties(properties);
    for(auto& table:draft_.tables) if(table.id==id) {
        if(table.properties==properties) return;
        table.properties=properties; changed_=true; return;
    }
}

// Content deletion retains cell identity. Remove owned structure/attachments
// first, then join direct paragraphs through existing history/range maps.
void Edit::clear_table_cells(ObjectId id,const std::vector<StoryId>& cells) {
    const auto table=find_table(draft_,id);
    std::unordered_set<StoryId> seen;
    for(auto cell:cells) if(std::find(table.cells.begin(),table.cells.end(),cell)==table.cells.end() || !seen.insert(cell).second)
        throw std::invalid_argument("Clear requires unique cells from one table");
    for(auto cell:cells) {
        std::vector<ObjectId> objects,fields;
        for(const auto& object:draft_.objects) for(const auto& bookmark:draft_.bookmarks)
            if(bookmark.id==object.anchor && paragraph_story(draft_,bookmark.range.first.position.paragraph)==cell) objects.push_back(object.id);
        for(auto object:objects) if(std::any_of(draft_.objects.begin(),draft_.objects.end(),[&](const auto& value) { return value.id==object; })) remove_anchored_object(object);
        for(const auto& field:draft_.fields) if(paragraph_story(draft_,field.at.position.paragraph)==cell) fields.push_back(field.id);
        for(auto field:fields) remove_field(field);
        const auto blocks=find_story(draft_,cell).blocks;
        for(const auto& block:blocks) if(block.kind==BlockKind::table) remove_table(block.id);
        const auto paragraphs=find_story(draft_,cell).blocks;
        const auto first=paragraphs.front().id;
        for(std::size_t i=1;i<paragraphs.size();++i) join_paragraphs(first,paragraphs[i].id);
        erase(first,0,find_paragraph(draft_,first).text.size());
    }
}

void Edit::remove_table_row(ObjectId id, std::size_t index) { remove_table_band(id, index, true); }
void Edit::remove_table_column(ObjectId id, std::size_t index) { remove_table_band(id, index, false); }

// Detach the band before collecting child ownership. Each deleted cell maps to
// its corresponding surviving neighbor, including carets in nested child stories.
void Edit::remove_table_band(ObjectId id, std::size_t index, bool row) {
    validate_structure(draft_);
    const auto original = find_table(draft_, id);
    const auto dimension = row ? original.rows : original.columns;
    if (index >= dimension) throw std::out_of_range("Table band index is outside the table");
    if (dimension == 1) { remove_table(id); return; }
    std::vector<StoryId> retained;
    std::vector<std::pair<StoryId, Position>> removed;
    const auto neighbor = index + 1 < dimension ? index + 1 : index - 1;
    for (std::size_t r = 0; r < original.rows; ++r) for (std::size_t c = 0; c < original.columns; ++c) {
        const auto cell = original.cells[r * original.columns + c];
        if ((row ? r : c) != index) { retained.push_back(cell); continue; }
        const auto adjacent = original.cells[(row ? neighbor : r) * original.columns + (row ? c : neighbor)];
        const auto& blocks = find_story(draft_, adjacent).blocks;
        const auto paragraph = std::find_if(blocks.begin(), blocks.end(), [](const auto& b) { return b.kind == BlockKind::paragraph; });
        removed.push_back({cell, {paragraph->id, 0}});
    }
    for (auto& table : draft_.tables) if (table.id == id) {
        if (row) --table.rows;
        else {
            --table.columns;
            if(!table.column_widths.empty()) table.column_widths.erase(table.column_widths.begin()+static_cast<std::ptrdiff_t>(index));
        }
        table.cells = std::move(retained);
        break;
    }
    for (const auto& [cell, fallback] : removed) remove_owned_content({}, {}, {cell}, fallback);
}

// Notes and first text frames own a distinct story. Legacy image attachments
// remain metadata-only; add_image supplies independently owned decoded pixels.
ObjectId Edit::add_anchored_object(AnchoredKind kind, BookmarkId anchor, const FrameGeometry& geometry) {
    validate_structure(draft_);
    check_object_anchor(draft_, anchor);
    check_geometry(geometry);
    if (kind != AnchoredKind::image && kind != AnchoredKind::text_box && kind != AnchoredKind::footnote)
        throw std::invalid_argument("Unknown anchored object kind");
    const auto id = allocate_id();
    StoryId content = body_story;
    if (kind != AnchoredKind::image) {
        content = allocate_id();
        const auto role = kind == AnchoredKind::text_box ? StoryKind::text_box : StoryKind::footnote;
        draft_.stories.push_back({content, role, id, {}});
        append_paragraph(content, "");
    }
    draft_.objects.push_back({id, kind, anchor, content, geometry});
    changed_ = true;
    return id;
}

// Copy validated pixels before changing the draft, then reuse ordinary anchored
// ownership so snapshots, structural deletion and undo share one resource lifetime.
ObjectId Edit::add_image(BookmarkId anchor, const FrameGeometry& geometry, std::uint32_t width,
                        std::uint32_t height, std::span<const std::uint8_t> rgba) {
    auto image = std::make_shared<const ImageData>(width, height, rgba);
    const auto id = add_anchored_object(AnchoredKind::image, anchor, geometry);
    draft_.objects.back().image = std::move(image);
    return id;
}

// Appending a frame is enough for the first flow-editing contract. It cannot
// introduce arbitrary cycles, clone text, or change another story's ownership.
ObjectId Edit::link_text_box(ObjectId tail, BookmarkId anchor, const FrameGeometry& geometry) {
    validate_structure(draft_);
    const auto previous = find_object(draft_, tail);
    if (previous.kind != AnchoredKind::text_box || previous.next_frame != 0)
        throw std::invalid_argument("Link requires the last text frame");
    check_object_anchor(draft_, anchor);
    check_geometry(geometry);
    const auto id = allocate_id();
    draft_.objects.push_back({id, AnchoredKind::text_box, anchor, previous.content, geometry});
    for (auto& object : draft_.objects) if (object.id == tail) object.next_frame = id;
    changed_ = true;
    return id;
}

void Edit::remove_table(ObjectId id) { remove_structure(id, true); }
void Edit::remove_anchored_object(ObjectId id) { remove_structure(id, false); }

// Compute the complete ownership/attachment closure before erasing registries.
// Removal maps let transient ranges collapse safely and exact history restore them.
void Edit::remove_structure(ObjectId id, bool table) {
    validate_structure(draft_);
    Position fallback{1, 0};
    if (table) {
        find_table(draft_, id);
        for (const auto& s : draft_.stories) {
            const auto block = std::find(s.blocks.begin(), s.blocks.end(), Block{BlockKind::table, id});
            if (block == s.blocks.end()) continue;
            // Prefer preceding paragraph, otherwise the first following paragraph.
            for (auto i = s.blocks.begin(); i != block; ++i)
                if (i->kind == BlockKind::paragraph) fallback = {i->id, find_paragraph(draft_, i->id).text.size()};
            if (fallback.paragraph == 1 && s.id != body_story)
                for (const auto& b : s.blocks)
                    if (b.kind == BlockKind::paragraph) { fallback = {b.id, 0}; break; }
        }
    } else {
        const auto& object = find_object(draft_, id);
        for (const auto& bookmark : draft_.bookmarks)
            if (bookmark.id == object.anchor) fallback = bookmark.range.first.position;
    }
    remove_owned_content(table ? std::vector<ObjectId>{id} : std::vector<ObjectId>{},
        table ? std::vector<ObjectId>{} : std::vector<ObjectId>{id}, {}, fallback);
}

// Shared closure for whole objects and deleted cell stories. No intermediate
// state is published: callers validate their input and Document validates commit.
void Edit::remove_owned_content(const std::vector<ObjectId>& table_ids, const std::vector<ObjectId>& object_ids,
                                const std::vector<StoryId>& story_ids, Position fallback) {
    std::unordered_set<ObjectId> tables(table_ids.begin(), table_ids.end()), objects(object_ids.begin(), object_ids.end());
    std::unordered_set<StoryId> stories(story_ids.begin(), story_ids.end());
    bool grew = true;
    while (grew) {
        const auto before = tables.size() + objects.size() + stories.size();
        for (const auto& s : draft_.stories)
            if (stories.contains(s.id))
                for (const auto& block : s.blocks)
                    if (block.kind == BlockKind::table) tables.insert(block.id);
        for (const auto& value : draft_.tables)
            if (tables.contains(value.id)) stories.insert(value.cells.begin(), value.cells.end());
        for (const auto& value : draft_.objects) {
            const auto bookmark = std::find_if(draft_.bookmarks.begin(), draft_.bookmarks.end(),
                                              [&](const auto& b) { return b.id == value.anchor; });
            const bool attachment_removed = stories.contains(paragraph_story(draft_, bookmark->range.first.position.paragraph));
            const bool content_removed = value.kind != AnchoredKind::image && stories.contains(value.content);
            if (objects.contains(value.id) || attachment_removed || content_removed) {
                objects.insert(value.id);
                if (value.kind != AnchoredKind::image) stories.insert(value.content);
            }
        }
        grew = before != tables.size() + objects.size() + stories.size();
    }
    std::unordered_set<ParagraphId> paragraphs;
    for (const auto& s : draft_.stories)
        if (stories.contains(s.id))
            for (const auto& b : s.blocks)
                if (b.kind == BlockKind::paragraph) paragraphs.insert(b.id);
    if (paragraphs.contains(fallback.paragraph)) fallback = {1, 0};
    std::erase_if(draft_.bookmarks, [&](const auto& b) {
        return paragraphs.contains(b.range.first.position.paragraph) || paragraphs.contains(b.range.last.position.paragraph);
    });
    std::erase_if(draft_.fields, [&](const auto& f) { return paragraphs.contains(f.at.position.paragraph); });
    for (const auto& paragraph : draft_.paragraphs) {
        if (!paragraphs.contains(paragraph->id)) continue;
        mutations_.push_back({detail::Mutation::remove, paragraph->id, fallback.paragraph, fallback.byte_offset, 0});
        transform_metadata(mutations_.back());
    }
    std::erase_if(draft_.paragraphs, [&](const auto& p) { return paragraphs.contains(p->id); });
    std::erase_if(draft_.tables, [&](const auto& t) { return tables.contains(t.id); });
    std::erase_if(draft_.objects, [&](const auto& o) { return objects.contains(o.id); });
    std::erase_if(draft_.stories, [&](const auto& s) { return stories.contains(s.id); });
    for (auto& s : draft_.stories)
        std::erase_if(s.blocks, [&](const auto& b) { return b.kind == BlockKind::table && tables.contains(b.id); });
    changed_ = true;
}

} // namespace turjan
