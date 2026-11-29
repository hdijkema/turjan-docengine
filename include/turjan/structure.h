// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/style.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace turjan {

using StoryId = std::uint64_t;
using ObjectId = std::uint64_t;
// Reserved root identity; allocated object/paragraph/bookmark/field IDs start at 1.
inline constexpr StoryId body_story = 0;
enum class StoryKind { body, table_cell, text_box, footnote };
enum class BlockKind { paragraph, table };
struct Block {
    BlockKind kind;
    ObjectId id;
    bool operator==(const Block&) const = default;
};
struct Story {
    StoryId id;
    StoryKind kind;
    ObjectId owner; // Table, first text frame, or note; zero only for the body.
    std::vector<Block> blocks; // Document order, independent of paragraph storage.
};
struct Table {
    ObjectId id;
    std::size_t rows;
    std::size_t columns;
    std::vector<StoryId> cells; // Row-major; each cell owns an independent story.
};
enum class AnchoredKind { image, text_box, footnote };
enum class Wrap { none, square };
struct FrameGeometry {
    // Twip offsets from the anchor paragraph's content-box origin, x-right/y-down.
    // This first authored profile has no page/margin-relative positioning switch.
    Twips x = 0;
    Twips y = 0;
    Twips width = 1440;
    Twips height = 720;
    Wrap wrap = Wrap::none;
    std::int32_t z_order = 0;
    bool operator==(const FrameGeometry&) const = default;
};
// Authored topology only: image bytes, wrapping and note/frame layout follow later.
struct AnchoredObject {
    ObjectId id;
    AnchoredKind kind;
    ObjectId anchor; // Existing collapsed bookmark; cannot be removed while used.
    StoryId content = body_story; // Image has no content story.
    FrameGeometry geometry;
    ObjectId next_frame = 0; // Acyclic flow; linked frames share one content story.
};

struct DocumentState;
struct Paragraph;

// goal: Resolve canonical topology/text without a Document, widget or mutable cache.
// pre: state is an immutable snapshot or the current Edit::state() draft.
// result: Borrowed objects, valid while state is unchanged/alive; unknown IDs throw
//         out_of_range. paragraph_story returns the unique direct owning story.
// internals: Scan snapshot-owned registries and ordered story blocks; no text copy.
const Story& find_story(const DocumentState& state, StoryId id);
const Table& find_table(const DocumentState& state, ObjectId id);
const AnchoredObject& find_object(const DocumentState& state, ObjectId id);
const Paragraph& find_paragraph(const DocumentState& state, ObjectId id);
StoryId paragraph_story(const DocumentState& state, ObjectId paragraph);

// goal: Reject orphaned/ambiguous/cyclic topology before publishing any edit.
// pre: state contains valid UTF-8/style values produced by Edit.
// result: No mutation; invalid_argument for structural inconsistency.
// internals: Check unique IDs, block ownership, anchor scope, child-story roles and
//            linked-frame/ownership chains. Also checks bookmark/field endpoints.
void validate_structure(const DocumentState& state);

} // namespace turjan
