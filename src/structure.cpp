// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/document.h"
#include <algorithm>
#include <limits>
#include <unordered_map>
#include <unordered_set>

namespace turjan {

namespace {
// Imported/candidate dimensions must never wrap or divide by zero during lookup.
void check_cell_grid(const Table& table) {
    if(!table.rows || !table.columns || table.rows>std::numeric_limits<std::size_t>::max()/table.columns ||
       table.cells.size()!=table.rows*table.columns)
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
    return table.cells[row*table.columns+column];
}
std::optional<TableCellAddress> table_cell_address(const Table& table,StoryId cell) {
    check_cell_grid(table);
    const auto at=std::find(table.cells.begin(),table.cells.end(),cell);
    if(at==table.cells.end()) return {};
    const auto index=static_cast<std::size_t>(at-table.cells.begin());
    return TableCellAddress{index/table.columns,index%table.columns};
}

// Validate before allocation and copy so decoder/caller buffers never become
// mutable aliases of authored pixels retained by snapshots or history.
ImageData::ImageData(std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgba)
    : width_(width), height_(height) {
    check_image(width, height, rgba.size());
    rgba_.assign(rgba.begin(), rgba.end());
}

// Metadata is bounded UTF-8, separate from paragraph text and table geometry.
void validate_table_properties(const TableProperties& value) {
    if(value.alignment!=TableAlignment::left && value.alignment!=TableAlignment::center && value.alignment!=TableAlignment::right)
        throw std::invalid_argument("Invalid table alignment");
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
        if(width<=216) throw std::invalid_argument("Table column width must exceed cell padding");
        total+=width;
    }
    if(total>std::numeric_limits<Twips>::max()) throw std::invalid_argument("Table width exceeds the supported range");
}

const Story& find_story(const DocumentState& state, StoryId id) {
    for (const auto& story : state.stories) if (story.id == id) return story;
    throw std::out_of_range("Unknown story id");
}
const Table& find_table(const DocumentState& state, ObjectId id) {
    for (const auto& table : state.tables) if (table.id == id) return table;
    throw std::out_of_range("Unknown table id");
}
const AnchoredObject& find_object(const DocumentState& state, ObjectId id) {
    for (const auto& object : state.objects) if (object.id == id) return object;
    throw std::out_of_range("Unknown anchored object id");
}
const Paragraph& find_paragraph(const DocumentState& state, ObjectId id) {
    for (const auto& paragraph : state.paragraphs) if (paragraph->id == id) return *paragraph;
    throw std::out_of_range("Unknown paragraph id");
}

// Paragraph storage is a registry; only a story's blocks define document order.
StoryId paragraph_story(const DocumentState& state, ObjectId paragraph) {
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
    for (const auto& style : state.styles) unique(style.id);
    for (const auto& p : state.paragraphs) {
        require(bool(p), "Null paragraph allocation");
        unique(p->id);
        paragraphs.emplace(p->id, p.get());
    }
    for (const auto& s : state.stories) {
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
        require(table.cells.size() == table.rows * table.columns, "Wrong table cell count");
        validate_table_widths(table);
        validate_table_properties(table.properties);
        tables.emplace(table.id, &table);
    }
    require(tables.size() == table_parent.size(), "Unknown table block");
    for (const auto& object : state.objects) {
        unique(object.id);
        objects.emplace(object.id, &object);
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
    std::unordered_map<StoryId, std::size_t> frame_counts;
    for (const auto& object : state.objects) {
        const auto* at = bookmarks.at(object.anchor);
        const auto a = at->range.first.position;
        const auto b = at->range.last.position;
        require(a.paragraph == b.paragraph && a.byte_offset == b.byte_offset &&
                at->range.first.affinity == at->range.last.affinity, "Object anchor must remain collapsed");
        require(object.geometry.width > 0 && object.geometry.height > 0, "Invalid frame dimensions");
        require(object.geometry.wrap == Wrap::none || object.geometry.wrap == Wrap::square, "Unknown wrap policy");
        if (object.kind == AnchoredKind::image) {
            require(object.content == body_story && object.next_frame == 0, "Image cannot own text/flow");
            if (object.image) check_image(object.image->width(), object.image->height(), object.image->pixels().size());
            continue;
        }
        require(!object.image, "Only an image object can own image pixels");
        const auto* story = stories.at(object.content);
        if (object.kind == AnchoredKind::footnote) {
            require(story->kind == StoryKind::footnote && story->owner == object.id && object.next_frame == 0,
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
    try { validate(state); }
    catch (const std::out_of_range&) { throw std::invalid_argument("Structure references a missing object"); }
}

} // namespace turjan
