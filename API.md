# Turjan++ API - experimental SDK 0.19.1

Current architecture/compatibility assessment: [Typelior report, 7 December 2026](../FLTK/typelior/docs/ARCHITECTURE-STATUS-2026-12-07.md). Dated capability sections below retain their original scope.

Public headers live under `include/turjan`; C++ names use `turjan`. Consumers choose
independently installed components through `find_package(turjan-docengine CONFIG)`.

| Target | Headers and responsibility | Additional libraries |
| --- | --- | --- |
| `turjan::core` | document/style/structure/fields/text_editor: model, commands/history, ranges and validated checkpoint import | utf8proc 2.12, threads |
| `turjan::shaping` | shaping: immutable owned font bytes and directed glyph runs | HarfBuzz |
| `turjan::layout` | layout/layout_session: body flow, geometry and background current-revision publication | FriBidi, UniBreak |
| `turjan::renderer` | render: clipped RGB images and exact-position embedded-font PDF | Cairo, FreeType, pixman, zlib |

Core-only package discovery never searches for optional typography/rendering/GUI
dependencies. No engine target links FLTK. Font discovery, UI translations, native
input/clipboard and storage policy belong to hosts/adapters.

## Ownership and command authority

Create/use/destroy Document, TextEditor, LiveRange and Connection on the owner
thread. Document owns canonical state and bounded undo/redo. Edits build a private
draft; invalid input or exceptions publish nothing. Successful edits publish an
immutable monotonic revision, map ranges and notify scoped observers. Reentrant
writes from an edit/notification are rejected.

Snapshots are owning immutable shared values, safe for background reads and valid
after Document destruction. Only snapshot is a cross-thread Document operation.
Observers are nonthrowing; their Connection must die before callback context.
IDs are stable and allocated from one monotonic space across text/topology/metadata.

Positions use paragraph ID and **UTF-8 byte offsets**, distinct from graphemes/glyphs.
LF is an intra-paragraph soft break; paragraph boundaries are separate blocks.
Tracked ranges retain affinity and transform through edits and exact undo/redo.
TextEditor owns one independent selection and issues body/table-cell replacement, break,
grapheme deletion/movement and guarded composition commands without a GUI buffer.
Typing groups coalesce history while publishing every individual edit revision.
move_word(-1/+1, extend) adds logical Unicode-category token movement/selection,
including internal apostrophes and paragraph/space skipping, with table barriers.
It uses the existing pinned utf8proc/core dependency and needs no layout or GUI.
This basic lexical policy does not promise dictionary/UAX29 word segmentation.
erase_word(-1/+1) deletes one such span within the current paragraph, or exactly
the selected range. At a paragraph edge it joins one adjacent paragraph, while
table/document barriers are no-ops. Each actual edit undoes atomically with exact
tracked caret/reference restoration. This adds no persisted fields or dependencies.

## Typography and output

FontFace copies and owns exact supplied bytes. Directed shaping uses worker-local
HarfBuzz state. Layout accepts explicit style/fallback bindings and physical twips;
it never discovers/substitutes OS fonts implicitly. Its initial basic body profile
has explicit limitations in [LAYOUT.md](docs/LAYOUT.md). Unsupported rich constructs
reject rather than silently disappear.

LayoutResult retains source snapshot, fonts and canonical line/page/glyph geometry.
Hit/selection queries consume that geometry without reshaping. LayoutSession owns
one coalescing joinable worker, requests cooperative cancellation for obsolete jobs
and returns only current-snapshot output/errors. It makes no GUI calls.

PageRenderer is a thread-confined Cairo/FreeType resource owner over those positions.
It returns owned bounded RGB regions or writes PDF to an explicit path. It performs
no reflow. A failed PDF write can leave a partial file; atomic saving belongs to
the host. Native screen zoom/DPI/selection are not engine inputs.
ink_bounds measures optional actual glyph outlines of one canonical line in page
twips, using the same faces/positions. The widget uses it to invalidate changed
old/new ink without rerasterizing unaffected tiles. It is not incremental layout.
An optional RasterPalette overload supplies temporary paper/ink colors for clipped
UI selection. Normal raster/PDF output and authored typography stay unchanged.

## Persistence boundary

Document::checkpoint captures one immutable state and allocator frontier.
Document(checkpoint) deep-copies and validates a complete recovered graph before
publication into a fresh owner/history. This is not a file format and contains no
widget, selection or undo stack. Typelior owns its versioned SQLite encoding and
durable publication. Namespace/repository extraction changes no authored fields
or encoding. A pre-extraction synthetic checkpoint is tested byte-for-byte.

Per-header/per-source contracts are linked in [MODULES.md](docs/MODULES.md).
The adapter's [native editing profile](../FLTK/fltk-writer/docs/EDITING.md) records
platform input limits; engine geometry does not imply complete Word compatibility.

## Initial editable rectangular tables

TextEditor::insert_table(rows, columns) inserts at a collapsed body caret and
enters its first cell; remove_table() deletes the caret's owning table. Commands
are atomic and undo restores original ranges. move_cell(-1/+1) navigates row-major
and exits into neighboring body paragraphs without creating rows. Ordinary text,
break, word and clipboard projections operate in one body or cell story. Cross-cell
text selection and spanning intervening tables reject explicitly.

LayoutPage::cells and LineBox::story expose canonical equal-column geometry with
108-twip padding, automatic shared row heights and 10-twip grid lines. Rows paginate
intact; oversized rows, excessive depth and cell page-break-before reject. Cairo clips cell
glyphs and paints the same grid for RGB/PDF. No dependency or persisted field changes.
This experimental C++ structure extension requires consumers to rebuild.
See [table decision](../FLTK/fltk-writer/docs/adr/035-editable-tables.md).

## Image resource foundation

ImageData(width, height, rgba) copies a tightly packed top-to-bottom straight-alpha
RGBA8 span. Dimensions are 1..8192, at most 16M pixels and exact byte length.
Edit::add_image(bookmark, frame, width, height, rgba) creates an anchored object
owning shared immutable pixels; ordinary history/snapshots share the allocation,
while Document(checkpoint) independently copies it at import. Pixel sizes differ
from authored twip display geometry. Legacy metadata-only images remain valid.

This is a resource/history API; object layout still rejects, with no app image
insertion or clipboard command yet. Decoding and color conversion belong to hosts.
There is no required image codec/dependency in core. Consumers must rebuild after
the experimental AnchoredObject structure extension.

## Insert rows and columns

Edit::insert_table_row/column(id, before) adds an empty band at an index including
the end. Existing cell/story/paragraph IDs and text survive; new cells copy adjacent
paragraph formatting without page-break-before. Result dimensions are bounded to
64 each. TextEditor::insert_table_row/column(after) targets the current cell,
inserting above/left for false and below/right for true, then enters the matching
new cell. One undo restores the original selection and dimensions atomically.
No stored fields change. Row/column deletion, resizing and merging remain open.

## Nested table profile

TextEditor::insert_table accepts a collapsed cell caret as well as body text, with
at most 16 table levels. Undo restores the parent caret; inner row/column/delete
commands target the nearest owning table. Tab exits return to adjacent parent-cell
paragraphs. Cross-story/plain text selection across the inner table still rejects.

Layout recursively measures nested tables in parent content widths and grows the
containing row. Rows remain intact with split disabled. The current opt-in
row/span profile also continues oversized flexible nested rows using the same
planner after enclosing margins/headers reserve space. Unsupported exact/header/
rotated splitting, too-narrow columns, excessive depth and cell page breaks reject. Deepest containing
rectangles determine hits. Same canonical boxes drive Cairo clipping/grid in RGB/PDF
and native damage. No persisted fields or dependencies change. See ADR-038.

## Character formatting, SDK 0.2

```cpp
auto document = std::make_shared<turjan::Document>();
turjan::TextEditor editor(document);
editor.insert("plain word");
editor.select({{{1, 6}}, {{1, 10}}});
editor.format_characters({{}, {}, true, {}}); // Bold only the selected word.
auto values = editor.character_format(); // Optional effective/mixed properties.
```

Paragraph::characters holds sparse resolved UTF-8 byte spans over paragraph
defaults. Edit::format_characters(id,first,last,patch) supports scalar boundaries;
TextEditor requires whole-grapheme body/cell selections and provides one undo entry
across touched paragraphs. Spans preserve family/size/B/I independently; no text,
identity, bookmark or live range is changed by formatting. Insertion/deletion and
paragraph split/join preserve surviving effective values. Joining different default
fonts retains the right font as direct overrides under the left paragraph.

At a caret, format_characters changes this editor's pending typing style only.
Insertion commits it with text; local selection movement resets it. Other editors
have separate pending state. clear_typing_format lets hosts clear it for undo/redo
or paragraph-preset choices. character_style_at lends a value while its paragraph/
snapshot lives; character_spans returns an owned complete projection.

set_style updates paragraph defaults/layout while retaining nonredundant direct
values; clear_character_styles explicitly resets those overrides. Presets can use
both in one transaction. The first run model stores full resolved character values,
not per-property cascading inheritance or linked style definitions. Default-equal
overrides coalesce away. Underline/color/highlight, paragraph-mark-specific style,
context across font boundaries in joining scripts and richer typing caret geometry
remain future work. UI samples/fonts are not resolved by core.

Paragraph/TextEditor C++ layouts changed: rebuild all static consumers against
0.2. Typelior's explicit codec preserves old v1/v2 reads and uses v3 when spans are
present; native struct layout is never a storage format. Feature tests remain in
Typelior model/layout/viewport/recovery suites, independently of GUI in core.

## Managed paragraph styles, SDK 0.3

```cpp
turjan::StyleId heading = 0;
document.edit("Define heading", [&](turjan::Edit& edit) {
    turjan::NamedStyle body; body.name = "Body"; body.character.size = 220;
    auto normal = edit.add_named_style(body);
    turjan::NamedStyle title; title.name = "Chapter";
    title.based_on = normal; title.next = normal; title.character.bold = true;
    heading = edit.add_named_style(title);
    edit.apply_named_style(1, heading);
});
document.edit("Change heading", [&](turjan::Edit& edit) {
    auto value = turjan::find_named_style(edit.state(), heading);
    value.character.size = 360; edit.update_named_style(value);
});
```

NamedStyle owns ID, immutable nontranslated key, unique display name, base/next
IDs and optional font/layout properties. Definitions inherit each absent property;
zero base uses defaults. Zero next retains the current style; TextEditor Enter
uses an explicit next reference, while soft breaks and low-level structural splits
do not. The core validates names, keys, global identities, missing references and
cycles/depth above 64. Next cycles are permitted, since each Enter takes one step.

Paragraph::style_definition links a definition; style stores its resolved cache.
Definition edits update descendants/usages atomically, retaining direct property
groups, direct text spans and explicit paragraph page-break overrides. Style
application clears direct spans unless reset_characters=false (surviving Enter
text). Removal rejects other definitions' base/next references; otherwise it
detaches usages preserving their ink. Undo restores definitions, links and caches
with the existing immutable history. Split and new table cells retain links.

Current direct paragraph origins remain group-scoped and text spans remain fully
resolved; they can mask changed base font values. Named character/list styles,
full direct-property inheritance, advanced pagination/decorations/language and
complete Word style precedence remain open. No UI, storage or implicit OS font
lookup is added. Rebuild all static consumers for SDK 0.3. Typelior writes v4 when
style definitions exist while preserving exact v1-v3 encoding otherwise.

## Exact font-resource updates, SDK 0.3.1

FontFace retains optional FontVariation design coordinates alongside copied bytes
and collection index. Tags are big-endian OpenType tags; coordinates must be finite,
unique, known and within the face's fvar ranges. Invalid input throws without
changing a document. variations() borrows until the last owning FontFace dies.
HarfBuzz and FreeType/Cairo consume the same axes; no device metric or GUI font
selection enters canonical layout.

```cpp
// Owner-thread host has lazily acquired exact resources for a new family.
session.set_fonts(resolved_bindings);
```

set_fonts validates nonempty/unambiguous family/B/I bindings, creates an immutable
owning configuration and cancels/queues work for the existing snapshot. It clears
the previous current result/error without replacing the document, views or undo
history. Invalid input leaves current resources/result intact. Jobs retain their
configuration and generation; both generation and snapshot must match to publish.
Previously retained LayoutResults remain valid with their original resources.
Options remain fixed. Construct/poll/update/destroy on the document owner thread;
calling set_fonts from another thread throws. Old two-argument FontFace construction
remains available. Static consumers require SDK 0.3.1 and rebuild consistently.
See [fonts](docs/FONTS.md) and the [session contract](include/turjan/layout_session.h.design.md).

## Missing-face synthesis, SDK 0.3.2

```cpp
turjan::FontSynthesis effects{true, true}; // Only when real B/I faces are absent.
turjan::FontFace fallback(bytes, collection_index, variations, effects);
```

synthesis() returns retained flags; existing constructors default to neither.
The host chooses source resources; the engine applies the same effects to shaping,
advance metrics, outline bounds, RGB and embedded-font PDF. Bold uses the pinned
FreeType embolden strength with HarfBuzz advance adjustment. Italic uses the pinned
12-degree slant and explicit output font matrices. Authored family/B/I, IDs/history
and all storage formats are unchanged. Static consumers require SDK 0.3.2. See
[the decision](../FLTK/fltk-writer/docs/adr/046-missing-font-style-synthesis.md).

## Character appearance, SDK 0.4

See [character appearance](docs/CHARACTER-APPEARANCE.md) for independent properties, complete typing
patches, clear/case commands, exact font metrics, script geometry and common RGB/
PDF/ink damage. Rebuild static consumers for changed public structures. Typelior
owns persistence and behavioral/output qualification.

## Font effects, SDK 0.5

See [character appearance](docs/CHARACTER-APPEARANCE.md)
for the complete property/command/layout/render chain, display caps, hidden policy,
underline patterns/color, output qualification and explicit limitations. Public
structures require rebuilt consumers; no GUI/database dependency enters core.

## Screen raster profile, SDK 0.5.1

PageRenderer::text_antialias selects portable unhinted grayscale (default), grayscale_hinted, subpixel_rgb or
subpixel_bgr for opaque physical screen rasters. Setter rejects an invalid enum
without changing state. Light outline hinting in screen modes keeps canonical advances
and unhinted ink/PDF geometry. Default automatic ink is black; authored colors remain.
OS/display preference discovery belongs to the native host, never the engine.
LCD is presentation only and assumes an appropriate pixel-aligned display. See
[render contract](include/turjan/render.h.design.md).

## Book character typography, SDK 0.6

Tracking, horizontal scale, manual baseline position and kerning policy/threshold now participate in canonical styles, mixed selection, typing/history and common wrap/caret/ink/PDF geometry. Defaults preserve prior rendering; rebuild static consumers. See [properties, flow, limits and qualification](docs/BOOK-TYPOGRAPHY.md). Typelior conditionally stores these additions in v7 payloads; SQLite remains a host concern.

## Current paragraph and architecture increment

See [current responsibilities and contracts](docs/PARAGRAPH-FORMATTING.md) for SDK 0.7 line spacing, private host dialog composition, optional native numeric controls, recovery compatibility and explicit remaining architecture/performance work.

## Table band deletion, SDK 0.8.1 (2026-12-03)

Edit::remove_table_row/column(table,index) remove one zero-based band atomically.
Indices outside the current dimension throw std::out_of_range. Remaining cell
identities/text/order stay unchanged. Removed cells, nested tables, anchored
objects and their owned stories/bookmarks/fields are collected through the same
ownership closure as whole-table deletion; external REF targets become unresolved.
Live ranges map to offset zero in the corresponding next band, otherwise the
previous band. Removing the last band removes that table, exiting to its parent.
Undo restores original content, resources, topology and registered byte selections.
TextEditor exposes current-cell remove_table_row/column(), rejecting body context.

The shared remove_owned_content helper stays private to Edit. Band deletion first
detaches cell membership, then removes each deleted cell's closure with its own
neighbor fallback. Document validates/publishes the completed transaction only.
This adds methods without changing public value layouts or checkpoint fields.
Rebuild static consumers against SDK 0.8.1. GUI/recovery policy remains in the host.
Merged cells, custom widths, row splitting and structural multi-cell selection are
still outside the equal-column rectangular profile.

## Preferred table widths (2026-12-04)

SDK 0.9.0 adds authored preferred column widths and recursive structural minima,
shared by layout/hit/raster/PDF. Static consumers rebuild for the appended Table
member. See [model, commands, geometry and limits](docs/TABLE-WIDTHS.md).

## Structural selections and table properties, SDK 0.10

TextEditor owns tracked, view-local cell rectangles; Edit owns atomic content clearing,
band history and validated table properties. Layout shares aligned/indented cell
geometry with hits and output. Rebuild static consumers for changed public layouts.
See [API, command flow, ownership and limits](docs/TABLE-SELECTION.md).

## Logical cell query boundary, SDK 0.10.1

Selection/TSV, band edits and row/nested-minimum layout now resolve cell coordinates
through table_cell_at and table_cell_address in structure.cpp. These pure lookups
check grid cardinality and bounds without duplicating whole ownership validation.
Forward lookup is constant-time; reverse lookup searches owned story order and
returns absent for a foreign story. No mutation, allocation, history or payload
change occurs. Static callers of new symbols link the rebuilt archive.

This is preparation for explicit spanning coverage; rectangular ownership remains
the only implemented model. Merging/splitting, span validation, content moves and
history maps must be implemented together before exposing native commands. The
[ordered execution plan](../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) tracks the next increments. Core still
owns no FLTK or SQLite policy.

## Cell spans, merge and split (SDK 0.11)

Canonical unique cell owners now carry explicit coverage when merged. Atomic merge,
split/refinement, band edits, tracked selections and common layout/ink/PDF use the
same topology. Rebuild static consumers for changed public layouts. See
[ownership, API, algorithms, persistence and limits](docs/TABLE-SPANS.md).

## Split and join tables (0.11.1)

```cpp
ObjectId lower = 0;
document.edit("Split table", [&](turjan::Edit& edit) {
    lower = edit.split_table(table_id, 2); // zero-based; lower begins at row 3
});
document.edit("Join tables", [&](turjan::Edit& edit) {
    edit.join_tables(table_id); // consumes the compatible next sibling/gap
});
```

Queries `table_split_allowed` and `table_join_candidate` share the mutation
eligibility contract with hosts. Widths/properties/content IDs are preserved;
vertical spans crossing a split reject; incompatible neighbors return no candidate.
See [complete topology and separator contract](docs/TABLE-SPANS.md). Additive SDK
0.11.1 requires rebuilding static clients to use the new methods.

## Vertical cell alignment (SDK 0.12.0)

Cell alignment belongs to the stable cell `Story`, not paragraph formatting.
`Edit::set_cell_vertical_alignment(cell, CellVerticalAlignment::center)` changes
one owner; `TextEditor::align_cells_vertically` applies one atomic edit to the
selected root owners, otherwise the caret cell. `cell_vertical_alignment()` is
absent for mixed values or a non-cell caret. `selected_cell_stories()` returns
copied structural-selection owner IDs without recursively formatting nested cells.

Top is the default. New split/band cells inherit a neighbor; merge retains the
upper-left owner. Table split/join retain each moved cell's value. Invalid enums
and non-cell formatting reject; repeated values publish no revision. Standard
snapshot history restores values without rewriting paragraphs or their identities.

Layout measures the complete cell flow before offsetting it within its final,
possibly spanning rectangle. Center consumes half the free height, bottom all of
it. Outer borders and row heights remain fixed; paragraphs, baselines and nested
rectangles move together. Screen/PDF and hit/caret/selection share that geometry.
With no spare height the three positions look identical. Row height controls,
custom margins, text direction and complete Word/DOCX parity remain open.

The public Story layout changes: rebuild static clients. There is no FLTK or
SQLite dependency in the engine. Typelior owns conditional checkpoint v13 and
synthetic model/recovery/layout/native qualification.

## Logical row heights (SDK 0.13.0)

`TableRowHeight{RowHeightRule::minimum,720}` authors a 720-twip lower bound;
`exact` fixes the outer row rectangle to that value. Automatic requires zero and
grows with content. `Edit::set_table_row_height(table,row,height)` applies one
logical row. `TextEditor::set_row_height(height)` formats selected closed rows,
otherwise rows covered by the caret cell; `row_height()` is absent for mixed or
outside scope. Invalid values reject and repeated values are no-ops.

`Table.row_heights` is an optional complete row set; all-auto canonical edits
retire the vector. Insertion inherits a neighbor, deletion removes its record,
table split/join slice/concatenate, and grid refinement divides values while
preserving total authored height (invalid zero subdivisions reject atomically).
Merge leaves logical row properties intact. Text and owning IDs never change.

Content grows auto/minimum rows. Spanning deficits increase flexible rows only.
Exact overflow is retained and reported as a vertical layout issue, while final
cell/ancestor clipping bounds paint, borders, hit/selection/caret and ink damage.
`visible_vertical_bounds(LineBox/ LayoutCell)` supplies the shared visible extent;
zero height means hidden retained content. The renderer and native view consume
the same final-page geometry, with no second layout or text truncation.

Table/LineBox/LayoutCell public layouts change: rebuild static consumers against
SDK 0.13. Typelior owns conditional v14 persistence and native property drafts;
engine code has no FLTK/database dependency. Exact here measures the complete
outer rectangle; this does not claim Word's historical extra-bottom-padding
behavior. Full row splitting/pagination, manual row dragging and margins remain
separate work. See ADR 074 in fltk-writer for source-backed reference and limits.


## SDK 0.14 table geometry and appearance

`Edit::set_cell_margins` and `set_cell_shading` affect stable cell owners.
`format_table_borders(table, rectangle, scope, optional_border)` authors shared
logical segment overrides; null restores preset inheritance, explicit none removes.
`TableProperties` contains hundredths-percent parent width, RTL logical column
order, a native table preset and six appearance flags. These public struct changes
require rebuilt static consumers. See [geometry](docs/TABLE-WIDTHS.md) and
[appearance](docs/TABLE-APPEARANCE.md) for all bounds/history/topology contracts.

`LayoutPage::rows` describes logical rows independently of spans; `borders` owns
resolved visible grid segments. `table_row_heights` reads current geometry;
`table_content_widths` measures intrinsic widths with supplied immutable fonts.
`LayoutSession::preview(snapshot)` runs private owner-thread validation using the
session's retained font bindings without publishing or queuing. `font_bindings()`
returns shared immutable resources; neither method discovers fonts or changes state.


## Cell text orientation, SDK 0.15

`Story::text_direction` and `Edit::set_cell_text_direction` provide horizontal,
clockwise and counterclockwise direct paragraph flow. New/refined cells inherit;
merge retains its surviving owner. No UTF-8 bytes or paragraph IDs change.

```cpp
document.edit("Rotate cell text", [&](turjan::Edit& edit) {
    edit.set_cell_text_direction(cell, turjan::CellTextDirection::clockwise);
});
```

The caller supplies an existing cell owner. Invalid owner/enum throws, equal values
are no-ops, and immutable snapshots/history retain ordinary atomic semantics.
Nested tables keep independent direction. Core storage does not depend on FLTK.

Raw LineBox/run/caret coordinates remain in horizontal shaping space when a
quarter-turn is present. Use `line_point` / `inverse_line_point`, `line_rectangle`,
`line_bounds` and `caret_rectangle` for physical markers/input. These are pure
geometry helpers on valid immutable lines; an outside caret stop throws.
`line_bounds` includes side clipping for rotated content; `visible_vertical_bounds`
intersects the physical row/ancestor clip. Caret rectangles are zero-width normally,
zero-height after rotation; native drawing adds the device stroke thickness.

Canonical layout and content fitting share intrinsic inline measurement, independent
of paragraph alignment. Blank inline space belongs to its rotated text column for
hit testing. Renderer CTM, ink bounds, selection and writer input use that frame.
Rebuild static clients against SDK 0.15. See [cell direction](docs/CELL-TEXT-DIRECTION.md)
for exact/minimum/auto measurement, overflow, nesting and current limitations.

## Repeated table headers (SDK 0.16, 2026-12-05)

`Table::header_rows` counts contiguous leading source rows, independently of the
header appearance flag. `Edit::set_table_header_rows` validates the prefix and
rejects vertical spans crossing its boundary. Equal values are no-ops; errors
leave the published snapshot/history unchanged. Insert/delete/refinement and
split/join retain defined prefix membership. A lower independent header cannot
silently become a non-leading header during join.

Layout copies measured header bands onto continuation pages, retaining the same
story/paragraph IDs. `LineBox`, `LayoutCell` and `LayoutRow::repeated` distinguish
derived occurrences. Reserve the prefix with the next intact data band, move it
to the next page if needed and reject impossible fits. Continuation junctions
use the header's bottom border once. Source row measurement ignores repeated
occurrences. Shared projection, clips, renderer and hit/selection APIs apply.

See [TABLE-HEADERS.md](docs/TABLE-HEADERS.md) for the full contract and limits.
Static consumers must rebuild for SDK 0.16 public struct layouts. No FLTK,
SQLite or new third-party dependency enters the engine.

## Keep a fitting table together (SDK 0.17)

`TableProperties::keep_together` defaults to false. The existing validated
`Edit::set_table_properties` authors the option in one history step; equal values
are no-ops. Splits inherit it, join requires matching properties. Canonical layout
measures all intact bands. If their total fits one page body but not the remaining
space, move the whole table to the next page. If it is taller than the body,
ordinary band pagination and repeated headers remain active. Keep-with-next
paragraph lookahead reserves the whole table only when that complete group is
feasible; oversized groups fall back to the existing minimum-fragment policy.

Nested tables remain inside their parent intact band. This does not implement
splitting an oversized row or floating placement. Typelior's Table page owns the
private checkbox/preflight, writer owns no new state. Conditional v19 appends the
complete unique table-ID/boolean set to complete v18; false defaults retain exact
older encodings and the SQLite schema is unchanged. Rebuild static SDK clients.
Host tests exercise fitting/oversized tables, repeated headers, chained
introductions, history/split/join, private drafts and isolated recovery.

SDK 0.19.2 reuses the existing row/span paginator recursively for opted-in
oversized nested rows. Natural child units are retained privately; derived flat
fragments keep source IDs, byte offsets and logical heights. No public ABI/model
or conditional v21 checkpoint change; rebuild static consumers. See
[recursive flow contract](docs/TABLE-ROW-CONTINUATIONS.md) for temporary ownership,
conservative packing, Word header-policy differences and remaining limits.

## SDK 0.19.3: shared floating-placement edits

Edit::set_object_placement atomically reanchors/repositions an image or text frame,
including a frame with ordinary table content. It preserves content/pixels/links,
rejects invalid anchors/cycles before changing the draft and keeps equal placement
as a no-op. Existing checkpoint fields suffice; no model value-layout extension.
The installed core consumer exercises the new symbol. Floating layout, square
text exclusion and native controls remain pending; layout_document still rejects
anchored objects. See the [host plan](../FLTK/typelior/docs/ROADMAP.md#floating-floating-units-shared-foundation-and-delivery-plan).

## SDK 0.20: initial DOCX import/export

Enable TURJAN_BUILD_DOCX for `turjan::docx` and include `<turjan/docx.h>`. `import_docx(bytes)` returns a validated independent checkpoint; `export_docx(snapshot)` returns owned OPC ZIP bytes. Both preserve live documents and expose structured coverage reports; unsupported functional content rejects by default. The separate archive privately reuses MIT pugixml/miniz, with pinned vendored sources and installed notices.

See [the profile](docs/DOCX-PROFILE.md) for mappings, ownership, normalization, limitations and the full source/design map. Typelior tests/docx owns executable roundtrip/corpus tests and explicit Word reference captures. Typelior opens and saves DOCX through its File menu; arbitrary-document fidelity remains open. No canonical value layout or recovery codec changes are required.

## SDK 0.20.1: replacing a live document

`Edit::replace_document(checkpoint)` replaces every story, style, page value and resource in one atomic, exactly undoable edit; tracked selections collapse to the new body start and Undo restores them. Every allocated identity of the checkpoint must be at least the document's current ID frontier, so no earlier ID is reused. For a DOCX file, pass `DocxOptions::first_id = document.checkpoint().next_id` to `import_docx`; the default `0` keeps standalone numbering (first body paragraph 1). A violated precondition or invalid graph throws and leaves the document and history untouched. Static consumers rebuild for the appended option. See [the replacement contract](docs/DOCX-PROFILE.md#opening-into-a-live-document).

## SDK 0.20.2: replacement notifications and DOCX preservation

`Change::document_replaced` is true on a successful `Edit::replace_document` and
on Undo/Redo crossing its history entry. A grouped history entry retains the
marker when any constituent edit replaced the document. Ordinary edits and their
Undo/Redo report false, including those adjacent to a replacement. Rejected edits
publish no notification. The event is delivered after the new snapshot and tracked
ranges are published; observers keep their existing owner-thread/noexcept contract.

A host can clear an unsafe file association on this event and require Save As;
filename policy remains outside the engine. This transient history metadata adds
no authored value or checkpoint field. Rebuild consumers that read the new Change
member against SDK 0.20.2. DOCX conversion also retains saved narrow/equal grids
and reports theme normalization as information only with an actual RGB fallback;
see [the profile](docs/DOCX-PROFILE.md) and
[qualification](../FLTK/typelior/docs/QUALITY.md).

## SDK 0.20.3: modern table measurement

The public value/API layout is unchanged. Percentage tables measure the full
containing text extent before indentation. DOCX export explicitly selects mode
15; import reports legacy/default/unknown-mode percentage tables as unsupported.
See [the profile](docs/DOCX-PROFILE.md#modern-table-measurement-sdk-0203) for partial
import and exact scope. This does not claim zero outer-border or Word pixel deltas.

## Heading outline values (0.21)

ParagraphLayout::outline_level is 0..8 for heading levels 1..9, or 9 for body.
ParagraphLayoutPatch::outline_level is optional: absent inherits, explicit 9
removes an inherited heading role. Validation rejects other values atomically;
normal named-style/history operations preserve the property. It does not choose
font size, force a page break or generate a table of contents. DOCX preserves it
as w:outlineLvl. This public value-layout change requires rebuilt C++ consumers.
See [DOCX profile](docs/DOCX-PROFILE.md) and host checkpoint v22.

## SDK 0.22: mixed block selection

TextEditor::select_document selects the whole main story, including nested tables
first/last. Ordinary TextEditor::select accepts a range across tables as a mixed
BlockSelection over the nearest common owning story. Two independently tracked
collapsed endpoints preserve the rule that individual LiveRanges never cross
stories. Boundary paragraphs retain exact UTF-8/grapheme intervals; boundary table
blocks close over their whole owned cells. Grid selection stays separate.

selected_text, selected_paragraphs, character state/format/case, Delete and typing
replacement consume the same scope. Existing Edit primitives preserve outside
text, immutable source/IDs and atomic Undo. A table-only replacement uses the new
insert_paragraph(story,before,text) primitive. selection_boxes has an overload for
this scope; the native writer does not invent its own range order. State is view-local,
not recovery/DOCX data. Rebuild consumers with writer 0.3. Rich clipboard formats,
partial-cell boundaries across different tables and full Word selection parity
remain separate work; plain-text projection retains TAB/LF structure.

## Rotated peer frames (0.22.1)

layout_document and table_content_widths share final peer/span row geometry for
direct top-aligned rotated paragraphs. Several paragraphs share a single frame;
spacing progresses across the rotated columns. Font, paragraph, ID and history
values are unchanged. This corrects the qualified peer-height profile, not all
Word rotated auto-height or mixed nested/center-bottom cases. Static consumers
must relink to receive the new layout behavior.

## Compact rotated auto rows (0.22.2)

layout_document and table_content_widths may choose a one-line-height inline span
for a direct top-aligned rotated cell in one automatic row, provided all resulting
columns/glyphs fit without issues. Long/narrow content retains bounded intrinsic
measurement; explicit row heights, spans and mixed nested stories retain their
existing policy. Larger peer rows still replace the provisional frame. This
changes shared visible geometry without changing document values, history, file
formats or public signatures. Full Word clipping/row-border parity remains open.

## Signed paragraph side indents (0.22.3)

ParagraphLayout/ParagraphLayoutPatch accept signed physical left/right Twips.
Negative values extend paragraph text into the ordinary margins. Before/after
spacing, page margins and table-left-indent validation retain their own rules.
Layout uses the same signed origins for shaping, caret/hit and output and rejects
a nonpositive usable line width. DOCX direct/named side indents retain exact values
through export/reimport; malformed/out-of-range integers still reject. Types and
checkpoint encoding are unchanged; older engines may reject the newly admitted
values. This does not implement contextual spacing, columns, headers or numbering.

## Contextual paragraph spacing (0.23)

ParagraphLayout::contextual_spacing defaults to false. ParagraphLayoutPatch::contextual_spacing preserves absent/inherit versus explicit false. Set it through normal Edit style commands; before/after Twips remain authored. Layout derives same-style story-local gaps for body, cells, rotations and keep reservations. Direct formatting does not change named identity; distinct derived styles remain distinct. All static consumers must rebuild for the enlarged public aggregate.

## Semantic hyperlinks (0.24)

Paragraph::hyperlinks owns canonical HyperlinkSpan ranges, targets and tooltips. hyperlink_at returns a snapshot-borrowed half-open hit; validate_hyperlink_spans rejects noncanonical imported/recovered data. Edit::set_hyperlink(id,first,last,target,tooltip) changes only metadata; empty target removes a range, equal values are no-ops. Text primitives project metadata in the same COW history. Targets are UTF-8 opaque data up to 32768 bytes, without controls; no path/network behavior exists. Public Paragraph aggregate growth requires rebuilt consumers.


## Single-level lists (SDK 0.25)

ListDefinition owns id, decimal/bullet kind, positive start and a bounded pattern.
Paragraph.list references it; zero removes numbering. The counter identity is
independent of paragraph order and formatting. Add/bind through an atomic edit:

```cpp
document.edit("Numbered list", [](turjan::Edit& edit) {
    const auto list = edit.add_list(turjan::ListKind::decimal);
    edit.set_paragraph_list(1, list);
});
```

This changes semantics only; set paragraph left/first-line indents separately.
find_list borrows a definition from an immutable state. list_labels returns owned
UTF-8 values in body/nested-table reading order; secondary root stories have
separate counter scopes. Splitting inherits membership, joining keeps the first.
Invalid definitions/references reject atomically. No label bytes enter text or
live ranges. Font/layout/PDF consumers must rebuild for SDK 0.25 aggregates.

## Optional ligature policy (SDK 0.26)

CharacterStyle.ligatures and RunProperties.ligatures use LigatureMode. Values 0..15
are independent standard/contextual/historical/discretionary feature bits; zero
explicitly disables optional ligatures. font_default (16) retains the previous
HarfBuzz policy. CharacterFormatPatch absence inherits/keeps; query absence is
mixed. The four public aggregate extensions require rebuilt static consumers.

The existing character-style/edit pipeline applies this property without changing
UTF-8 source, grapheme positions or history ownership. HarfBuzz receives liga,
clig, hlig and dlig overrides; required-script features remain enabled normally.
Nonzero tracking still suppresses these optional ligatures. Unsupported font
features leave text valid. See DOCX-PROFILE.md for namespace and reset limitations.

## Distinct endnote ownership (SDK 0.27)

StoryKind::endnote and AnchoredKind::endnote are appended values; all old enum
values remain unchanged. add_anchored_object(endnote, collapsed_bookmark) creates
one matching owned story/empty paragraph. The reference follows normal anchor
maps; note content uses ordinary UTF-8 edits, history and owned-content deletion.
set_object_placement rejects both note kinds. Validation rejects role mismatches
and ownership cycles. Returned IDs follow the same monotonic document allocator.

This is the canonical prerequisite, not note marker layout/numbering, navigation,
DOCX import/export or complete-document admission. Those remain explicit gates.
Writer 0.9 matches SDK 0.27; recovery must understand v27 to store endnotes.

## Source-addressable note references (SDK 0.28)

Edit::insert_note(at, AnchoredKind::footnote/endnote) inserts one U+FFFC source
scalar, creates an exclusive after-affinity bookmark and a distinct owned note
story. The enclosing Document transaction publishes or rolls back all of them.
Positions before and after the reference differ by three UTF-8 bytes; the logical
atom is one character, not the number of digits it will eventually display.

AnchoredObject.inline_reference distinguishes managed slots from legacy zero-width
attachments and literal replacement characters. editing_boundaries(state, id)
returns source byte stops with managed atoms isolated from adjacent combining/
Prepend text, reusing normal Unicode segmentation on the other segments. The
ordinary grapheme_boundaries(text) API and literal U+FFFC remain untailored.

TextEditor uses these stops for selection, motion and deletion. Edit::erase owns
reference/whole-note deletion; remove_anchored_object also erases a managed slot.
Split/join, insertion and case maps keep the same reference IDs/positions. Removing
a note deletes its exclusive internal bookmark, not coincident caller bookmarks.
Undo restores content, styles, identities and registered live ranges atomically.

Raw plain-text copying includes U+FFFC, without its note body/metadata. Pasting
that text does not create a managed note. Rich note clipboard is not implemented.
Note-content TextEditor contexts, note numbering/layout and DOCX admission remain
unsupported; use Edit primitives for the independent story for now. SDK 0.28 /
writer 0.10 require rebuilt aggregate consumers; conditional recovery v28 persists
managed identity explicitly and leaves older note-free profiles unchanged.

## Note policy and derived reference labels (SDK 0.29)

Include <turjan/notes.h>; turjan::core now installs that header. DocumentState.notes
owns NoteSettings. Edit::set_note_settings validates/copies it atomically, retaining
no-op and Undo behavior. Defaults match Word: decimal footnotes, lowerRoman endnotes,
start 1, continuous numbering, page-bottom footnotes and section-end endnotes.
The current format profile is decimal/lowerRoman/upperRoman, with starts 1..65535.
Placement is authored policy only; note layout still rejects unsupported flow.

note_labels(state, optional NoteLayout) returns owned values in body/nested-table
reference order, with independent foot/end counters, numeric/text labels and the
actual resolved source reference CharacterStyle. It does not write numbers into
text or create revisions. each_section operates on the single canonical section;
each_page requires complete current primary-reference page occurrences. Missing
context leaves that kind unresolved, stale revision throws RevisionConflict and
invalid/duplicate identities/pages reject. Secondary-story notes are explicitly
unsupported_story. Legacy unmarked attachments are not inline reference labels.

note_reference_at(state, Position) returns a snapshot-borrowed exact managed-slot
hit. New insert_note references use superscript through ordinary spans. The editor
isolates that appearance from ordinary typing/replacement, preserving explicit
user-selected typing style. Recovered older marker styles are not migrated.
Conditional v29 stores nondefault settings; rebuilt aggregate consumers are needed.
See DOCX-PROFILE.md for settings mapping and remaining actual-note admission gaps.

```cpp
#include <turjan/notes.h>
Document document;
document.edit("Endnote settings", [](Edit& edit) {
    auto settings = edit.state().notes;
    settings.endnotes.format = NoteNumberFormat::upper_roman;
    settings.endnotes.start = 9;
    edit.set_note_settings(settings);
    edit.insert_note({1, 0}, AnchoredKind::endnote);
});
const auto state = document.snapshot();
const auto labels = note_labels(*state); // labels.front().text == "IX"
```

This headless example needs `using namespace turjan` and the `turjan::core` target.
It demonstrates source policy/projection only; `labels` owns its values after the
snapshot is released. It does not enable note rendering or strict DOCX export.

## Managed endnote geometry (SDK 0.30)

layout_document now shapes resolved managed endnote labels at their exact source
slots and appends their original paragraph stories in reference order. The returned
Snapshot remains the original; no source text or paragraph IDs are projected into
a second document. LineBox.story retains the actual note owner. Generated numerals
have one canonical source cluster/two source sides even when Roman labels contain
many glyphs. Generated body prefixes have no editable source bytes.

Use the existing hit_test, selection_boxes, TextEditor, LayoutSession and
PageRenderer APIs. Note paragraphs are independent text contexts; cross-story
ranges still reject. Default separators and continuation pages are retained output,
shared by screen/PDF. Actual cell roles alone receive table clipping. No public
aggregate fields or checkpoint representation change.

The first profile admits managed endnotes with resolved counters and LTR markers,
paragraph-only note bodies and default markers/separators. Footnotes, page counters,
legacy/secondary/hidden/bidi markers, note tables and other objects remain explicit
errors. Actual DOCX note-part import/export stays unadmitted. See ADR 106 and the
single Typelior roadmap for authored marker/separator and navigation UI gates.

## Managed footnote geometry (SDK 0.31)

The same layout_document API now admits managed primary footnotes. Original note
paragraphs use the shared shaper/renderer; page-bottom/beneath-text settings reserve
space before main-flow placement. Feasible short notes start on their reference
page. Long notes continue in order; impossible co-located starts may defer later
notes. Existing hit_test/selection_boxes/TextEditor retain canonical source IDs.
No additional source buffer, generated editable digits or public aggregate exists.

Reference-bearing table bands stay intact; oversized bands reject. Long carry
drains before continuing tables or appended endnotes. Page counters, explicit note
page breaks, bidi/hidden/legacy/secondary markers, note tables and custom separators
remain outside the profile. Actual DOCX footnote/endnote parts remain unadmitted.
See writer ADR 107, private FootnoteFlow designs and host QUALITY for qualification.

## Managed note DOCX and markers (SDK 0.32)

import_docx/export_docx now map managed footnotes/endnotes with paragraph bodies,
standard automatic rule templates and real reference/own-marker elements. Original
UTF-8 source atoms and story ownership stay authoritative. Optional NoteMarker
retains resolved leading numeral style/gap; Edit::set_note_marker changes/resets it
through normal history with no-op validation. Native derived defaults materialize
on DOCX import. Custom marks/rules, note tables and legacy attachments remain strict
unsupported profiles, not opaque XML stored outside the model.

note_navigation_target(state, position) returns an owned source position from either
reference side to note text, or note text back to its reference. Ordinary text gives
nullopt; invalid offsets reject. It never scrolls, edits or retains pointers. Hosts
use ordinary current-layout selection/reveal. Rebuild static consumers for enlarged
AnchoredObject (writer 0.14); conditional recovery v30 is host-owned. See ADR 108.


## Editable memo stories and fields (SDK 0.34)

`ensure_header(distance, first_page)` returns an independently owned default/first
header story; the first-page option enables `different_first_header`. Page-relative
nonwrapping text boxes own normal text stories and are editable through TextEditor.
`ListDefinition.root/level/marker` and `NamedStyle.list` retain hierarchy, ancestor
counter resets and inherited list ownership. Labels remain generated layout values.

`insert_field` owns one source atom. PAGE/NUMPAGES require a final header occurrence;
DOCPROPERTY resolves owned custom string properties. `set_property` is atomic and
undoable. Static date controls preserve selected ISO/display/locale/calendar data.
`insert_math`/`set_math` own a validated immutable semantic tree. Ordinary erase,
whole-body replacement and explicit attachment removal preserve unrelated stories;
source caret offsets never count generated digits or formula glyphs.

Optional DOCX reconstructs standard fields, text boxes, custom property parts and
OMML. The native component admits frame-local formatting/navigation; no new widget
or application persistence dependency enters the standalone engine. This initial
horizontal math subset has no complete equation-editor dialog. Broader frame/field/
math variants remain explicit limits in [DOCX-PROFILE](docs/DOCX-PROFILE.md).


## Book sections and page stories (SDK 0.35)

Body paragraphs can own a terminating `section_end`; `final_section` describes the
last section. `SectionProperties` retain physical page setup, default/first/even
footer bindings, footer distance, first/even policy, section start and decimal page
restart. `mirror_margins` preserves the global facing-page policy. Footer stories
are independent editable paragraphs; typing/formatting/history use normal commands.
Split transfers the section boundary to its trailing paragraph; join keeps the
trailing format. LF remains a soft line break, FF an authored inline page break.

FrameGeometry additionally owns insets, wrap distances, fill/solid outline and
image-center rotation. Legacy VML rectangles normalize into the same owned text-box
model as modern DrawingML and export as ordinary DrawingML. No source XML blobs or
screenshots substitute for editing. Wide wrapped body frames reserve vertical flow;
narrow side wrapping, frame chaining and mixed physical page geometries remain
explicitly outside this initial layout profile.

See `src/docx_sections.cpp.design.md`, `src/page_stories.cpp.design.md` and the shared
writer ADR 111. PAGE display numbering is separate from physical page index/count;
header/footer ink is composed after body pagination. Screen/PDF and native source
hit geometry share one result. Typelior owns conditional v33 recovery and paths.


## Structured report stories and fields (SDK 0.36)

SectionProperties additionally retain resolved default/first/even header bindings
and header distance. Continuous boundaries leave current-page ink/header unchanged
and apply the new vertical page margins on later physical pages. The bounded
profile keeps one paper size and common horizontal margins. Legacy document-wide
headers remain compatible. LayoutPage.display_number exposes the final section
label independently from physical indexes and source caches.

ContentControl is typed local metadata over a cached scalar Field or whole cell
Story. External data bindings are detached with an explicit information report;
no server synchronization is implied. Edit::set_control_value changes local text,
declared dropdown display choices or an explicit validated date without deleting
its atom, ID, metadata or formatting. No-op/cancel does not create history. A
standalone scalar can wrap through the ordinary shaper while all fragments retain
only the original atomic source offsets. Mixed text/field wrapping remains open.

ContentsIndex retains a standard TOC instruction and tracked editable result range.
Nested PAGEREF values derive from actual bookmark placement using at most eight
pagination passes. Caches/history are unchanged; missing targets/nonconvergence
reject explicitly. Heading-list regeneration and a full index-options UI remain
separate. Conditional table appearance is normalized to direct cell/run values;
live named conditional-style editing and arbitrary manual masks remain open.

Private modules: docx_controls, docx_indexes, docx_table_styles, field_layout and
field_pagination. Existing paragraph shaping, graph validation and screen/PDF/input
geometry remain shared. Typelior owns local value dialogs, conditional recovery
v34, paths and qualification. See writer ADR 112 and the shared ROADMAP/QUALITY.

## Equal-width text columns (SDK 0.37)

PageSetup::columns retains authored count (1..12), gap and separator independently
from table grids. Existing Edit::set_page changes these values atomically, and
section page setups retain the same type. Rebuild static consumers for the new
page/retained-line fields. Conditional Typelior checkpoint v35 preserves them;
ordinary default documents retain historical encodings.

DOCX read/write uses standard equal-width cols properties. The initial layout
profile admits one paragraph body with one fixed column configuration; lists and
character/paragraph formatting reuse ordinary shaping. Overflow advances left to
right before allocating another physical page. Explicit page breaks remain physical.
Final-page balancing uses the same paginator with at most sixteen height trials;
it does not rewrite source or rebalance previously completed physical pages.
Separator strokes, source hits, screen/PDF and selection use retained geometry.
Body Up/Down in the widget follows reading order across column boundaries.

Unequal explicit widths, authored column breaks, mixed section column setups and
columns interacting with tables, fields, secondary stories or anchored objects
remain outside this layout slice. Unsupported layouts reject explicitly; metadata
admission is not a promise that every combination can be laid out. There is no
Word balancing/raster-equivalence or new performance-percentile claim. See private
column_layout/docx_columns designs and writer ADR 113; Typelior ROADMAP/QUALITY
own the qualification evidence. No external dependency is added.

## Word column reference correction (SDK 0.37.1)

Ordinary end-of-document columns fill their full available left column before
continuing on the right. Balancing every last page was incorrect. The bounded
balancing policy now requires an explicit continuous tail, retained through the
existing final_section metadata and standard DOCX type. The column rule follows
occupied flow height with a three-quarter-point stroke. This corrects the observed
Word reference without changing fonts, source text or margins to fit a fixture.
Normal and continuous synthetic cases are separate. General mixed-section and
compatibility-switch interactions remain outside the bounded column profile.
Exact retained roundtrips remain distinct from actual Word comparison; current
Word/PDF measurements and residual font-placement differences belong in QUALITY.


## SDK 0.41 storage and input boundary

Rebuild static consumers for changed DocumentState/LayoutPage/LayoutResult ABI.
`SharedVector<T>` uses ordinary C++ vector storage with shared immutable values;
mutable access detaches. Borrowed mutable references/iterators must not survive
mutation or a subsequent value copy. Read snapshot fields through their const
interface. Foreign checkpoint admission explicitly detaches registries, so an
existing caller alias cannot mutate an admitted document.

TextEditor uses a private fixed-write-set command for a single paragraph without
structural/object atoms. Generic Document::edit callbacks retain full graph/style
validation. Change::inline_text reports the controlled paragraph (zero for general
changes); observers still receive every canonical committed revision. Exact local
layout may publish synchronously, including bounded ordinary-flow restart/suffix
reuse. Unsupported dependencies retain current-generation worker publication.


ParagraphRegistry shares standard 256-reference blocks between canonical
revisions. Ordinary typing copies only the root block references and the affected
block, retaining unchanged immutable paragraph objects (UTF-8, spans and styles).
Its iterators are random access, not contiguous. Structural insertion/erasure
remains linear. SharedVector separately shares metadata and derived page/line
payloads; no persisted data format changes. The current latency qualification targets the supplied
ordinary one-column body/table profile; fields, notes, lists and complex section
flow continue through the established worker path.


LineBox run, caret and cluster vectors also use immutable shared values with
mutable detachment. Replacing one page line therefore shares the other lines'
shaped glyph payloads instead of deep-copying them. This is derived layout state;
canonical UTF-8, source offsets and serialized formats are unchanged. Static
consumers must rebuild for the SDK 0.41 ABI. Existing vector borrow rules apply.


New metadata with cross-range constraints must extend the fixed-command proof
or use general validation/invalidation, as contents indexes do. The optimization
is not permission for arbitrary edit callbacks to bypass graph validation.
