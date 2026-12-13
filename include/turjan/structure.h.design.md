# Canonical story/block API

This header defines authored topology, not layout or an application-side graph.
DocumentState owns Story, Table and AnchoredObject vectors. Paragraph storage stays
an immutable allocation registry; ordered Story::blocks define document order.
Each story contains at least one direct paragraph and can also contain tables.
Each table owns row-major cell stories. Notes own one separate story; a first text
frame owns a text-box story and later frames share it through an acyclic chain.
Images may carry owned decoded pixels as described below; layout/input remain open.

body_story is reserved ID zero. All allocated IDs use Document's existing global
monotonic allocator. Paragraph ID 1 and the old append-to-body API are preserved.
The zero content value on images means no child story, not ownership of the body.
Object attachments use collapsed, equally affinitized bookmarks so insertion cannot
turn them into accidental selected ranges. Unused anchors remain ordinary bookmarks.

find_* helpers return borrowed snapshot/draft values and throw out_of_range for an
unknown ID. References into an Edit draft expire on mutation/action return.
paragraph_story resolves direct ownership; a cell is distinct from its parent body.
validate_structure checks relationships without mutating state or constructing an
independent text model. It throws invalid_argument for malformed topology.

The source validator and Edit implementation have separate adjacent designs.
Typelior's canonical structure tests exercise this API through the public component.
Frame wrapping, table spans, rich review, image decoding and actual object layout
remain later features; the topology does not imply those are implemented.

Frame x/y offsets are twips from the anchor paragraph content-box origin, x-right/
y-down. This initial authored geometry has no page/margin-relative reference modes.
No positioned frame is produced until the later paragraph/object layout stage.

## Owned decoded image data

ImageData owns top-to-bottom, tightly packed straight-alpha RGBA8 bytes and pixel
dimensions. Its constructor copies the supplied span, validates dimensions 1..8192,
at most 16M pixels and exact width*height*4 length before allocating. Accessors lend
read-only bytes while the ImageData remains alive. It contains no file codec, native
surface, GUI pointer, color-profile conversion or authored display dimensions.

AnchoredObject::image is an optional shared_ptr<const ImageData>, allowed only on
image objects. Null preserves legacy metadata-only images. Normal snapshot/history
copies share immutable pixels; resource removal follows the object lifetime.
Document checkpoint import makes an independent deep copy. Image placement is still
FrameGeometry in physical twips. This first resource API does not enable image
layout, insertion UI, clipboard negotiation or original compressed-file preservation.
The experimental C++ structure extension requires all consumers to rebuild.

## Preferred table widths (2026-12-04)

Table appends column_widths (SDK 0.9): empty means automatic; nonempty contains
one preferred physical twip width per column. validate_table_widths checks count,
text padding and bounded total independently of ownership. Snapshot/history owns
values, never GUI pixels. See ../../docs/TABLE-WIDTHS.md for fitted geometry.

## Structural tables, SDK 0.10 (2026-12-04)

TableProperties appends alignment, left indent and accessibility metadata to Table. Defaults preserve old left-aligned geometry. validate_table_properties is shared by edits/import. This changes the public value layout in SDK 0.10; see ../../docs/TABLE-SELECTION.md.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

TableCellAddress plus table_cell_at/table_cell_address are pure public logical
lookup queries, used by selection, indexed band edits and layout. Indices are
zero-based. Forward lookup is O(1); inverse lookup is O(cells) and absent for an
unowned story. Invalid rectangular cardinality/overflow/zero dimensions reject;
forward out-of-bounds throws out_of_range. Full unique ownership is still checked
by validate_structure, not rescanned per point query. No existing public type or
serialized value changes. These queries currently describe rectangular cells;
spans/merge/split are the next model increment, not already accepted input.

## Spanning cells, SDK 0.11 (2026-12-04)

Unique table owners now have optional explicit extents parallel to cells. TableCellAddress includes rows/columns; validate_table_grid, table_cell_extents and table_rectangle expose complete coverage and selection closure. Empty spans preserves dense legacy storage. See ../../docs/TABLE-SPANS.md for ownership, limits and errors.

## B.2 (2026-12-04)

Shared pure split/join eligibility queries use the same parent order, span boundary and exact width/property policy as mutation. Unknown table IDs throw; incompatible topology yields false/nullopt. No borrowed result or retained cache.

Qualification lives in Typelior: table_topology.cpp, SQLite reopening, native shared views and table layout/PDF cases.

## Vertical cell alignment (2026-12-04)

CellVerticalAlignment is top/center/bottom. Story owns the default-top value only for table_cell stories, alongside stable ownership and blocks. This changes the public Story layout: SDK 0.12 requires rebuilding static clients; other story kinds must retain top.

## Row heights (2026-12-04)

TableRowHeight stores auto/zero or positive minimum/exact twips per logical row. Table.row_heights is empty for the default automatic profile; otherwise it covers every row. Pure query resolves defaults; validation bounds count/enums/values and total. Public Table layout changes in SDK 0.13.

## Table sections 1.2/1.3: sizing and cell geometry

CellMargins adds independently validated physical sides to stable cell stories. TableProperties adds hundredths-of-percent parent width and logical RTL column order. Defaults retain physical/automatic LTR and 108-twip margins. Rebuild consumers for SDK 0.14 public layouts.


## Table appearance extension

Shared logical-grid border overrides and cell-owned shading are validated and remapped through structural edits. Completed layout resolves presets and visible segments; Cairo consumes that same geometry for screen/PDF. See docs/TABLE-APPEARANCE.md for bounds, inheritance, merge/split and verification contracts.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

## Repeated header increment (2026-12-05)

Table owns a leading header row count; validate_table_headers forbids outside counts and crossing merged owners.

See engine docs/TABLE-HEADERS.md and Typelior [table chapter](../../../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) for contracts, qualification and open flow limits.

## Table flow and insertion increment (2026-12-05)

TableProperties::keep_together is conditional on complete table fitting one page; default false preserves old behavior.

## Simple row continuation increment (2026-12-05)

See [TABLE-ROW-CONTINUATIONS.md](../../docs/TABLE-ROW-CONTINUATIONS.md) for the complete
contract. SDK 0.18.0 adds opt-in row split permission and derived continuation/
logical-height fields. The private table_pagination module owns independent
whole-line cell cursors; layout owns measurement, page/header placement and final
border/clip resolution. Default rows remain intact and older source values keep
their semantics. Rebuild installed static consumers; no new dependency is added.

## Cell options and live margin defaults (SDK 0.19.0, 2026-12-07)

Story now owns CellOptions: wrap_text, fit_text and inherit_margins. Defaults are
wrapping on, fit off and table-margin inheritance on. TableProperties owns four
bounded default cell_margins. cell_margins(table,story) is the common resolution
boundary used by validation, recursive layout, intrinsic fitting, rotated text,
continuation and host controls; nested tables resolve their own defaults.

set_cell_options retains source IDs/text/styles; opting out of inheritance
materializes currently visible padding. set_cell_margins changes explicit padding
and disables inheritance only when the requested resolved value differs. Row/band
and cell splitting copy the neighboring owner's options. Ordinary immutable
snapshot/history transactions restore policy and physical frames together.

This adds public model/layout data: rebuild all static consumers against SDK
0.19.0 and writer 0.1.14. Host conditional checkpoint v21 stores policy/defaults;
legacy default profiles retain their earlier exact encoding and inferred policy.
See writer ADR 088 and host QUALITY.md for evidence and compatibility limits.

## Endnote ownership increment (2026-12-09)

SDK 0.27 / writer 0.9 append distinct endnote object/story roles while retaining
all historical enum values. Existing collapsed-bookmark ownership, text editing,
structure deletion, live ranges and Undo remain authoritative. Validation requires
a matching note role and forbids floating placement. Typelior selects checkpoint
v27 only for endnotes, widening enum admission only at that version; v1-v26 bytes
and note-free documents keep their previous profile. DOCX, numbering, layout and
native note navigation remain explicit later gates; no file admission is added.
See ADR 103 and the synthetic typelior-endnote-model regression.

## Atomic inline note references (2026-12-09)

SDK 0.28 appends AnchoredObject.inline_reference=false and exposes the U+FFFC
UTF-8 slot constant plus editing_boundaries(state, paragraph). An owned slot is a
note-only, exclusive, after-affinity bookmark at exactly one replacement character.
Literal replacement characters remain plain Unicode. The helper returns owned
boundary values; it never mutates a snapshot or retains font/GUI state.

## Note policy/appearance increment (2026-12-09)

NoteSettings owns independent foot/end format, positive start and restart policies,
plus placement intent. Word defaults are decimal/lowerRoman, start one, continuous,
page-bottom/section-end. each_section currently describes one canonical section;
these values do not create layout geometry or note-part admission.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

AnchoredObject appends optional NoteMarker: a resolved CharacterStyle and an optional owned NBSP gap. Only managed inline notes may carry it. Absent values keep the former derived superscript/gap default. Marker glyphs are not editable bytes and never alter paragraph defaults/reference spans. DOCX materializes marker appearance; conditional recovery v30 retains it.


## Default headers and inline pictures (SDK 0.33)

StoryKind::header is appended without renumbering historical roles. A bound header owns itself as a root-owned story. inline_reference now covers owned image atoms as well as notes; title/description belong only to images. ImageData remains immutable straight-alpha RGBA, shared across snapshots.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Page-relative FrameGeometry is explicit; historical false keeps paragraph-relative semantics. MathNode owns a bounded semantic tree and AnchoredKind::math is appended without reusing historical enum values. Managed equations own an exclusive U+FFFC bookmark, no child story or pixels. Page frames own ordinary text-box stories.


## Book compatibility increment (Windows profile qualified)

StoryKind::footer is appended without renumbering older kinds. FrameGeometry owns typed insets, wrapping distances, outline/background and image rotation. Snapshots own decoded pixels/text stories independently of XML.


## Structured-report compatibility (implementation in qualification)

ContentControl retains local type, alias, tag, Word metadata ID and dropdown choice library. Optional cell-owned controls wrap the existing Story, not a second cell/text owner. validate_content_control rejects unknown kinds/excess choices and invalid UTF-8 metadata.


## Scientific document increment (SDK 0.38)

MathKind appends fraction, superscript, subscript, equation_array, indexed_root and display_equation without changing historical values. Ordered operands retain semantic source; only the outer root can be display_equation. AnchoredObject.external_image is an inert UTF-8 URI, image-only and exclusive with owned pixels. Neither parsing nor rendering resolves it. Rebuild consumers of these public values.


## Margin-relative sidebar increment

FrameGeometry appends relative_to_margin and flip_horizontal. Page and margin origins are exclusive; reflected rectangular frames retain upright text. New flags are text-frame-only and remain immutable authored placement metadata, independent from derived anchor pages. Static consumers must rebuild for SDK 0.39.

## Floating table source placement (SDK 0.42)
`TablePlacement` is an optional value in `TableProperties`: numeric margin-relative x/y and four text distances in twips. Absence means ordinary block flow. Height is derived from real cell contents. The body table block itself anchors to its next direct body paragraph (previous at story end); there is no duplicate bookmark, shadow text box or persisted layout rectangle. Full graph validation rejects non-body floating tables.
