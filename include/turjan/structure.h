// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/style.h"
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace turjan {

using StoryId = std::uint64_t;
using ObjectId = std::uint64_t;
// Reserved root identity; allocated object/paragraph/bookmark/field IDs start at 1.
inline constexpr StoryId body_story = 0;
// Appended roles retain historical checkpoint values. Endnotes own independent
// text exactly like footnotes. Policy is canonical; physical note flow is layout.
enum class StoryKind { body, table_cell, text_box, footnote, endnote, header, footer };
enum class CellVerticalAlignment { top, center, bottom };
enum class CellTextDirection { horizontal, clockwise, counterclockwise };
enum class BlockKind { paragraph, table };
struct Block {
    BlockKind kind;
    ObjectId id;
    bool operator==(const Block&) const = default;
};
struct CellMargins {
    Twips top=108,right=108,bottom=108,left=108;
    bool operator==(const CellMargins&) const = default;
};
// Nonnegative bounded physical padding; independent of paragraph indents.
void validate_cell_margins(const CellMargins& margins);
enum class ShadingPattern { clear,horizontal,vertical,diagonal_up,diagonal_down,cross,diagonal_cross,percent_25,percent_50,percent_75 };
struct CellShading {
    std::uint32_t background=0x1000000,foreground=0x1000000; // Automatic: inherit paper/style, ink.
    ShadingPattern pattern=ShadingPattern::clear;
    bool operator==(const CellShading&) const = default;
};
void validate_cell_shading(const CellShading& shading);
struct CellOptions {
    bool wrap_text=true,fit_text=false;
    bool inherit_margins=true; // Resolve from owning table; explicit padding stays latent.
    bool operator==(const CellOptions&) const = default;
};
// Locally editable Word content-control metadata. External bindings are detached
// explicitly at interchange; no server or XPath evaluator is part of the engine.
enum class ControlKind { text, dropdown, date };
struct ControlItem {
    std::string display,value;
    bool operator==(const ControlItem&) const = default;
};
struct ContentControl {
    ControlKind kind=ControlKind::text;
    std::string name,tag;
    std::int32_t word_id=0;
    std::vector<ControlItem> items;
    bool operator==(const ContentControl&) const = default;
};
void validate_content_control(const ContentControl& control);
struct Story {
    StoryId id;
    StoryKind kind;
    ObjectId owner; // Table, first text frame, or note; zero only for the body.
    std::vector<Block> blocks; // Document order, independent of paragraph storage.
    CellVerticalAlignment vertical_alignment=CellVerticalAlignment::top; // Table cells only; others retain top.
    CellMargins margins; // Cell-owned; non-cell stories retain defaults.
    CellShading shading;
    CellTextDirection text_direction=CellTextDirection::horizontal; // Direct cell paragraphs; nested tables keep their own flow.
    CellOptions cell_options;
    std::optional<ContentControl> control; // Optional wrapper around one table cell.
};
enum class TableStyle { grid,plain,blue,gray,green };
enum class BorderLine { none,solid,dotted,dashed,double_line };
struct CellBorder {
    BorderLine line=BorderLine::solid;
    Twips width=10;
    std::uint32_t color=0x1000000;
    bool operator==(const CellBorder&) const = default;
};
struct TableBorder {
    bool horizontal;
    std::size_t row,column; // A single logical unit segment; no duplicate opposing edge.
    CellBorder style;
    bool operator==(const TableBorder&) const = default;
};
enum class BorderScope { all,outside,inside,top,right,bottom,left,horizontal,vertical };
void validate_cell_border(const CellBorder& border);
enum class TableAlignment { left, center, right };
// Position relative to the margins on the anchor page. The real source block
// anchors to its following body paragraph, or the preceding one at story end.
// Height remains derived from cell contents; this is not a text-box wrapper.
struct TablePlacement {
    Twips x=0,y=0;
    Twips distance_left=120,distance_top=0,distance_right=120,distance_bottom=0;
    bool operator==(const TablePlacement&) const = default;
};
struct TableProperties {
    TableAlignment alignment=TableAlignment::left;
    Twips left_indent=0;
    std::string title,description; // Stored accessibility metadata; export/UIA mapping is separate.
    Twips relative_width=0; // 0: physical/automatic; 1..10000: hundredths of parent percent.
    bool right_to_left=false; // Logical column zero appears at the right.
    bool keep_together=false; // Move a whole fitting table; paginate normally when taller than the body.
    TableStyle style=TableStyle::grid;
    bool header_row=false,total_row=false,first_column=false,last_column=false,banded_rows=false,banded_columns=false;
    CellMargins cell_margins; // Defaults for inheriting cell owners, not nested tables.
    std::optional<TablePlacement> placement;
    bool operator==(const TableProperties&) const = default;
};
void validate_table_properties(const TableProperties& properties);
struct TableCellAddress {
    std::size_t row,column;
    std::size_t rows=1,columns=1;
    bool operator==(const TableCellAddress&) const = default;
};
enum class RowHeightRule { automatic, minimum, exact };
struct TableRowHeight {
    RowHeightRule rule=RowHeightRule::automatic;
    Twips value=0; // Automatic requires zero; other rules require positive twips.
    bool allow_split=false; // Opt-in row continuation; exact heights remain intact.
    bool operator==(const TableRowHeight&) const = default;
};
struct Table {
    ObjectId id;
    std::size_t rows;
    std::size_t columns;
    std::vector<StoryId> cells; // Unique owners, ordered by their top-left grid anchor.
    std::vector<Twips> column_widths; // Empty: automatic equal columns; otherwise physical preferences.
    TableProperties properties;
    std::vector<TableCellAddress> spans; // Empty: legacy unit grid; otherwise one extent per owner.
    std::vector<TableRowHeight> row_heights; // Empty: all automatic; otherwise one per logical row.
    std::size_t header_rows=0; // Contiguous leading source rows; zero disables repetition.
    std::vector<TableBorder> borders; // Sparse shared segment overrides; absent inherits table style.
};
// goal: Resolve physical padding from a cell's explicit or owning-table defaults.
// pre: cell belongs to table; valid margins/options. Returns a value, no mutation.
// internals: Read cell_options.inherit_margins; explicit latent margins survive.
CellMargins cell_margins(const Table& table,const Story& cell);
// Complete bounded coverage/unique ownership validation; no overlaps or holes.
void validate_table_grid(const Table& table);
// Normalized extents parallel to unique cells; private returned value, no mutation.
std::vector<TableCellAddress> table_cell_extents(const Table& table);
// Expand a nonempty in-bounds rectangle until every intersected cell is wholly included.
TableCellAddress table_rectangle(const Table& table,TableCellAddress rectangle);
// goal: Resolve logical grid positions and unique cell owners consistently.
// pre: A Table from a validated snapshot/draft; zero-based logical coordinates.
// result: Unique cell owner or its full span; absent reverse lookup if not owned.
//         Invalid grid shape throws invalid_argument; an outside position throws
//         out_of_range. No mutation, allocation, history or retained references.
// internals: Resolve implicit unit grids or explicit extents. Selection,
//            band edits and layout share this boundary rather than index formulas.
StoryId table_cell_at(const Table& table,std::size_t row,std::size_t column);
std::optional<TableCellAddress> table_cell_address(const Table& table,StoryId cell);
// Validate preferred width count, positive text space and bounded total. No mutation.
// This is also the boundary for indexed edits and imported checkpoint values.
void validate_table_widths(const Table& table);
// Validate the complete optional row set: auto/zero or positive minimum/exact.
// Value query resolves the implicit automatic profile; throws for an outside row.
void validate_table_heights(const Table& table);
TableRowHeight table_row_height(const Table& table,std::size_t row);
void validate_table_borders(const Table& table);
// Prefix in bounds, with no spanning owner crossing its boundary.
void validate_table_headers(const Table& table);

enum class AnchoredKind { image, text_box, footnote, endnote, header, math };
enum class NoteNumberFormat { decimal, lower_roman, upper_roman };
enum class NoteRestart { continuous, each_section, each_page };
enum class FootnotePlacement { page_bottom, beneath_text };
enum class EndnotePlacement { section_end, document_end };
struct NoteNumbering {
    NoteNumberFormat format=NoteNumberFormat::decimal;
    std::uint32_t start=1; // Positive first-profile Word unsignedShort range.
    NoteRestart restart=NoteRestart::continuous;
    bool operator==(const NoteNumbering&) const = default;
};
struct NoteSettings {
    NoteNumbering footnotes;
    NoteNumbering endnotes{NoteNumberFormat::lower_roman}; // Word's default, not ECMA's decimal default.
    FootnotePlacement footnote_placement=FootnotePlacement::page_bottom;
    EndnotePlacement endnote_placement=EndnotePlacement::section_end;
    bool operator==(const NoteSettings&) const = default;
};
// UTF-8 source slot for a managed inline note. A literal copy of this character
// has no ownership/semantics without a matching inline_reference object.
inline constexpr std::string_view note_reference_character="\xef\xbf\xbc";
enum class Wrap { none, square };
// Derived note numeral appearance, separate from editable note text. A gap is
// one owned nonbreaking space in the marker run, not a source character.
struct NoteMarker {
    CharacterStyle style;
    bool gap=false;
    bool operator==(const NoteMarker&) const = default;
};
struct FrameGeometry {
    // Twip offsets, x-right/y-down: paragraph content origin by default, physical
    // page origin when relative_to_page is true. Layout qualifies each placement profile.
    Twips x = 0;
    Twips y = 0;
    Twips width = 1440;
    Twips height = 720;
    Wrap wrap = Wrap::none;
    std::int32_t z_order = 0;
    bool relative_to_page=false; // Otherwise offsets remain paragraph-relative.
    std::int32_t rotation=0; // DrawingML 1/60000 degree clockwise, image center.
    Twips inset_left=0,inset_top=0,inset_right=0,inset_bottom=0;
    Twips wrap_left=0,wrap_top=0,wrap_right=0,wrap_bottom=0;
    CellBorder border{BorderLine::none,10,0x1000000};
    std::uint32_t background=0x1000000; // Automatic means transparent.
    bool relative_to_margin=false; // Physical content-margin origin on the anchor's page; exclusive with relative_to_page.
    bool flip_horizontal=false; // Symmetric rectangular text-frame reflection; text itself remains upright.
    bool operator==(const FrameGeometry&) const = default;
};
// goal: Own decoded, tightly packed, top-to-bottom straight-alpha RGBA8 pixels.
// pre: Dimensions 1..8192, at most 16M pixels; rgba.size() == width*height*4.
// result: Copies input bytes; invalid dimensions/length throw invalid_argument.
// internals: One independent vector, shared as const by anchored objects/snapshots.
//            File decoding, color-profile conversion and placement belong elsewhere.
class ImageData {
public:
    ImageData(std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> rgba);
    std::uint32_t width() const noexcept { return width_; }
    std::uint32_t height() const noexcept { return height_; }
    std::span<const std::uint8_t> pixels() const noexcept { return rgba_; }
private:
    std::uint32_t width_, height_;
    std::vector<std::uint8_t> rgba_;
};

// Compact semantic mathematics, independent of OOXML nodes and renderer state.
// A sequence has ordered children; radical/delimiter/display have one operand.
// Function/base-script/fraction/indexed-root have two ordered operands (name and
// argument/base and script/numerator and denominator/degree and radicand).
// Arrays retain ordered rows. Text is UTF-8; normal selects upright math text.
enum class MathKind { sequence, text, radical, delimiter, function,
    fraction, superscript, subscript, equation_array, indexed_root, display_equation };
struct MathNode {
    MathKind kind=MathKind::sequence;
    std::string text;
    bool normal=false;
    std::vector<MathNode> children;
    bool operator==(const MathNode&) const = default;
};
// Pure bounded validation: <=512 nodes, depth<=16, <=4096 total UTF-8 bytes.
// Malformed arity, foreign payload or invalid text throws invalid_argument.
void validate_math(const MathNode& root);

// Authored attachment/geometry and optional owned image pixels. Layout follows later.
struct AnchoredObject {
    ObjectId id;
    AnchoredKind kind;
    ObjectId anchor; // Existing collapsed bookmark; cannot be removed while used.
    StoryId content = body_story; // Image/math have no content story.
    FrameGeometry geometry;
    ObjectId next_frame = 0; // Acyclic flow; linked frames share one content story.
    std::shared_ptr<const ImageData> image; // Image only; null retains legacy metadata-only objects.
    bool inline_reference=false; // Note/image: owns one U+FFFC at its exclusive, after-affinity bookmark.
    std::optional<NoteMarker> note_marker; // Absent: derive superscript + gap from first paragraph.
    std::shared_ptr<const MathNode> math; // Math only; immutable semantic ownership.
    std::string title, description; // Image accessibility metadata; UTF-8, no executable content.
    std::string external_image; // Image-only inert URI; mutually exclusive with pixels. Never fetched by the engine.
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
// Pure command eligibility shared by editor and hosts. Split requires an interior
// row boundary untouched by vertical spans. Join resolves the following sibling
// table, directly adjacent or across one empty, unreferenced paragraph. Columns,
// preferred widths and all properties must match; combined rows cannot exceed 64.
// Unknown table IDs throw; incompatible topology returns false/nullopt.
bool table_split_allowed(const Table& table,std::size_t before_row);
std::optional<ObjectId> table_join_candidate(const DocumentState& state,ObjectId first);
const AnchoredObject& find_object(const DocumentState& state, ObjectId id);
const Paragraph& find_paragraph(const DocumentState& state, ObjectId id);
StoryId paragraph_story(const DocumentState& state, ObjectId paragraph);

// goal: Resolve editor stops without merging an owned note slot with adjacent marks.
// pre: Valid immutable state; paragraph exists. No mutation or retained references.
// result: UTF-8 byte boundaries, including both sides of each owned U+FFFC atom.
// internals: Reuse Unicode grapheme boundaries for plain segments separated by
//            managed note slots. Literal U+FFFC and ordinary Unicode are unchanged.
std::vector<std::size_t> editing_boundaries(const DocumentState& state,ObjectId paragraph);

// goal: Reject orphaned/ambiguous/cyclic topology before publishing any edit.
// pre: state contains valid UTF-8/style values produced by Edit.
// result: No mutation; invalid_argument for structural inconsistency.
// internals: Check unique IDs, block ownership, anchor scope, child-story roles and
//            linked-frame/ownership chains. Also checks bookmark/field endpoints.
void validate_structure(const DocumentState& state);

} // namespace turjan
