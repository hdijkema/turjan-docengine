# Source module map

| Module | Responsibility |
| --- | --- |
| [document.h](../include/turjan/document.h), [implementation](../src/document.cpp) | Immutable state, atomic commands, tracked ranges, grouped history and validated checkpoint import |
| [style.h](../include/turjan/style.h), [implementation](../src/style.cpp) | Resolved paragraph styles and authored twips/page validation |
| [structure.h](../include/turjan/structure.h), [validation](../src/structure.cpp), [edits](../src/structure_edit.cpp) | Canonical stories/tables/frames/notes and atomic ownership/deletion |
| [Canonical math](../src/math.cpp.design.md), [native boxes](../src/math_layout.cpp.design.md) | Immutable bounded expressions, atomic source ownership, generated glyph/rule geometry |
| [Page frames](../src/docx_frames.cpp.design.md), [OMML](../src/docx_math.cpp.design.md) | Standard namespace-aware interchange into editable owned stories/semantic expressions |
| [fields.h](../include/turjan/fields.h), [implementation](../src/fields.cpp) | Bookmark references and revision-bound semantic field evaluation |
| [text_editor.h](../include/turjan/text_editor.h), [implementation](../src/text_editor.cpp) | Headless body commands with independent tracked selection |
| [shaping.h](../include/turjan/shaping.h), [implementation](../src/shaping.cpp) | Exact font ownership and worker-local directed run shaping |
| [layout.h](../include/turjan/layout.h), [implementation](../src/layout.cpp) | Bidi/fallback, line/page flow, glyph/caret/hit geometry |
| [layout_session.h](../include/turjan/layout_session.h), [implementation](../src/layout_session.cpp) | Coalesced background current-revision layout and joined lifetime |
| [render.h](../include/turjan/render.h), [implementation](../src/render.cpp) | Canonical clipped RGB, measured glyph ink and embedded-font PDF |
| [CMakeLists.txt](../CMakeLists.txt), [config](../cmake/turjan-docengine-config.cmake.in) | Independent build, separate exports and conditional package discovery |
| [document contracts](../tests/document.cpp), [installed consumer](../tests/consumer/main.cpp) | Core behavior and source-independent package contracts |

Each listed maintained file has its own adjacent `<filename>.design.md` for public
contracts or internal chains/lifetimes/failures. [Architecture](ARCHITECTURE.md)
connects these modules to the widget/application, and [API](../API.md) explains use.

## Per-source contracts

- Document: [API](../include/turjan/document.h.design.md), [internals](../src/document.cpp.design.md).
- Styles: [API](../include/turjan/style.h.design.md), [internals](../src/style.cpp.design.md).
- Topology: [API](../include/turjan/structure.h.design.md), [validation](../src/structure.cpp.design.md), [edits](../src/structure_edit.cpp.design.md).
- Fields: [API](../include/turjan/fields.h.design.md), [internals](../src/fields.cpp.design.md).
- Text commands: [API](../include/turjan/text_editor.h.design.md), [internals](../src/text_editor.cpp.design.md).
- Shaping: [API](../include/turjan/shaping.h.design.md), [internals](../src/shaping.cpp.design.md).
- Layout: [API](../include/turjan/layout.h.design.md), [internals](../src/layout.cpp.design.md).
- Worker: [API](../include/turjan/layout_session.h.design.md), [internals](../src/layout_session.cpp.design.md).
- Rendering: [API](../include/turjan/render.h.design.md), [internals](../src/render.cpp.design.md).
- Packaging: [build](../CMakeLists.txt.design.md), [config](../cmake/turjan-docengine-config.cmake.in.design.md).

The initial table path is TextEditor::insert_table -> canonical structure_edit ->
layout.cpp paragraph_lines/row placement -> LayoutPage::cells -> render.cpp clip/grid.
Text commands remain story-local. [Profile and limits](LAYOUT.md#equal-column-table-profile).

ImageData in structure.h/structure.cpp owns bounded decoded RGBA bytes;
structure_edit.cpp attaches them through Edit::add_image and document.cpp isolates
checkpoint imports. This foundation is independent of the later image layout/input
adapter. It introduces no core image-codec or storage dependency.

## Character format layer

[character_format.cpp](../src/character_format.cpp) and
[design](../src/character_format.cpp.design.md) own sparse canonical spans, effective
queries, patches and COW edit maps. The
[private map header](../src/character_format_internal.h.design.md) connects them to
text primitives. Public contracts live in document/style/text_editor headers;
there is no additional engine or GUI dependency. Typelior owns the new core-only
and native/output/recovery qualification sources.

```mermaid
flowchart LR
    UI[Selected word / typing controls] --> E[TextEditor selection and typing state]
    E --> D[Document atomic Edit]
    D --> S[Immutable text and character spans]
    S --> L[LayoutSession and styled grapheme runs]
    L --> P[Shared RGB / PDF glyph output]
    S --> R[Host versioned checkpoint codec]
```

A caret choice stays view-local until insertion; paragraph layout/preset policy
remains a separate host command. All public static SDK clients rebuild for 0.2.

## Managed definitions

[named_styles.cpp](../src/named_styles.cpp.design.md) owns definition lookup, base
resolution and add/update/apply/remove commands. Its
[internal contract](../src/named_styles_internal.h.design.md) supplies restore/commit
validation to document.cpp. style.h supplies optional property values; document.h
owns NamedStyle and paragraph links/cache. structure.cpp shares the identity space,
TextEditor follows next styles on Enter and structural insertion retains links.
Typelior owns dialog/command policy, native/model/output tests and payload v4.

## Font resources, SDK 0.3.1

[shaping.h](../include/turjan/shaping.h.design.md) owns exact byte/index/variation
inputs; [shaping.cpp](../src/shaping.cpp.design.md) validates coordinates and uses
worker-local HarfBuzz state. [render.cpp](../src/render.cpp.design.md) applies those
same axes to retained FT faces. [LayoutSession](../src/layout_session.cpp.design.md)
owns immutable font configurations and generation-checked background publication.
Discovery and actual OS-resource/UI/PDF feature qualification belong to Typelior.

## Missing style fallback, SDK 0.3.2

FontFace now retains optional FontSynthesis bold/italic flags alongside bytes,
index and axes. The host prefers real matching faces and enables only missing
effects. HarfBuzz receives explicit embolden/slant; render.cpp shares bold ink and
the italic font matrix between bounds/RGB/PDF. This extends resource inputs only,
without toolkit/OS/persistence dependencies. See
[ADR-046](../../FLTK/fltk-writer/docs/adr/046-missing-font-style-synthesis.md) and
[API](../API.md#missing-face-synthesis-sdk-032) for behavior and qualification.

## Character appearance, SDK 0.4

See [character appearance](CHARACTER-APPEARANCE.md) for independent properties, complete typing
patches, clear/case commands, exact font metrics, script geometry and common RGB/
PDF/ink damage. Rebuild static consumers for changed public structures. Typelior
owns persistence and behavioral/output qualification.

## Font effects, SDK 0.5

See [character appearance](CHARACTER-APPEARANCE.md)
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
[render contract](../include/turjan/render.h.design.md).

## Book character typography, SDK 0.6

Tracking, horizontal scale, manual baseline position and kerning policy/threshold now participate in canonical styles, mixed selection, typing/history and common wrap/caret/ink/PDF geometry. Defaults preserve prior rendering; rebuild static consumers. See [properties, flow, limits and qualification](BOOK-TYPOGRAPHY.md). Typelior conditionally stores these additions in v7 payloads; SQLite remains a host concern.

## Current paragraph and architecture increment

See [current responsibilities and contracts](PARAGRAPH-FORMATTING.md) for SDK 0.7 line spacing, private host dialog composition, optional native numeric controls, recovery compatibility and explicit remaining architecture/performance work.

Band removal follows TextEditor::remove_table_row/column -> indexed Edit command
-> private ownership closure/removal maps -> Document commit/history. The same
closure serves whole-table/object removal. Public contracts and per-source designs
above describe neighbor mapping and nested resource lifetime; GUI/recovery remain
host responsibilities. SDK 0.8.1 adds methods without new persisted/value fields.

Preferred columns live in Table (structure.h); structure.cpp validates imported
values, structure_edit.cpp assigns/preserves bands, and layout.cpp resolves parent
fitting/nested minima. The reusable view owns the gesture. See TABLE-WIDTHS.md.

## Structural selections and table properties, SDK 0.10

TextEditor owns tracked, view-local cell rectangles; Edit owns atomic content clearing,
band history and validated table properties. Layout shares aligned/indented cell
geometry with hits and output. Rebuild static consumers for changed public layouts.
See [API, command flow, ownership and limits](TABLE-SELECTION.md).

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
[ordered execution plan](../../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) tracks the next increments. Core still
owns no FLTK or SQLite policy.

## Cell spans, merge and split (SDK 0.11)

Canonical unique cell owners now carry explicit coverage when merged. Atomic merge,
split/refinement, band edits, tracked selections and common layout/ink/PDF use the
same topology. Rebuild static consumers for changed public layouts. See
[ownership, API, algorithms, persistence and limits](TABLE-SPANS.md).

B.2: table_edit.cpp also implements table_split_allowed/table_join_candidate and Edit split/join; table_selection.cpp exposes editor commands and resolves reparented endpoints. Contracts: [TABLE-SPANS.md](TABLE-SPANS.md).

## SDK 0.12: vertical cell alignment

See [cell metadata, edit/editor API, layout and limits](../API.md). Rebuild all static clients for the changed Story layout. Engine state/layout remain independent of FLTK and host persistence.

## SDK 0.13: row height and visible geometry

See [row values, edit/editor scope, clipping and limits](../API.md). Rebuild all static consumers for Table/LineBox/LayoutCell layouts. Row state, history and geometry remain canonical; no FLTK or SQLite dependency is added.


## Table sizing and appearance (2026-12-04)

Table geometry and appearance: [widths](TABLE-WIDTHS.md), [shared borders/fills](TABLE-APPEARANCE.md).


## Cell text orientation (2026-12-05)

SDK 0.15 stores cell direction in core Story metadata. Layout retains horizontal glyph/cluster ownership plus a quarter-turn frame; rendering and hit/selection helpers project it. Intrinsic fitting uses the same inline measurement. See CELL-TEXT-DIRECTION.md for row budgets, alignment and nested isolation.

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

See [TABLE-HEADERS.md](TABLE-HEADERS.md) for the full contract and limits.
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

## Simple row continuations (2026-12-05)

[The row continuation contract](TABLE-ROW-CONTINUATIONS.md) documents the new
private table_pagination module, authored opt-in flag, per-cell cursors, repeated
margins, source geometry, constraints and guarded profiles. Engine owns all flow;
writer consumes geometry; Typelior owns native properties, recovery and tests.
SDK 0.18.0 requires rebuilt static consumers. Nested/vertical-span flow remains open.

## Cell paragraph links (SDK 0.18.1)

The existing row continuation planner now honors feasible keep-with-next chains
inside direct cell paragraphs. Cached intervals reserve successor starts/tails;
source styles and the existing Paragraph dialog/recovery remain authoritative.
Impossible links relax before keep-lines/widow preferences on a fresh body.
No API/ABI/dependency/format change accompanies this patch. See
TABLE-ROW-CONTINUATIONS.md for priorities and remaining recursive flow limits.

## Nested continuation, SDK 0.18.2

Measured CellUnit index ranges let the private table_pagination planner move intact
child row bands between outer-row pieces. Nested repeat headers, keep-together,
source identities and parent caret ownership share canonical geometry. Main
emission preserves nested repeated flags. Public ABI/model and checkpoint v20 are
unchanged; static consumers must rebuild for the behavior patch. See engine
TABLE-ROW-CONTINUATIONS.md and writer ADR 084 for the precise profile and limits.

## Connected span increment (SDK 0.18.3)

The private span_page planner evaluates consecutive whole logical rows against
persistent canonical owner cursors. Terminal tails may grow only the last physical
row of a candidate; source_height retains the original measurement. split_spans
emits each intersecting owner once per page, including empty caret ownership and
nested header units. span_start shares first-group feasibility with lookahead.
Closed continuation borders also cover owners beginning on an earlier page.
Every connected row must opt in and fit fresh. Public ABI/model/checkpoint v20 are
unchanged; see TABLE-ROW-CONTINUATIONS.md and writer ADR 085 for exact limits.

## Vertical alignment increment (SDK 0.18.4)

CellFlow caches authored leading spacing and vertical alignment. origin normalizes
whole-cell measured slack; break decisions use natural extents. place_cell applies
center/bottom spare space after the physical frame is known and moves all chosen
nested geometry/header occurrences together. Single rows plan first, then emit;
spans reuse that emission. Exhausted owners retain aligned endpoint caret geometry.
Intact measurement, logical sizing and canonical IDs/bytes remain authoritative.
See TABLE-ROW-CONTINUATIONS.md and writer ADR 086 for contracts and Word evidence.

SDK 0.18.5: table_pagination now retains a logical-row/height-budget cursor as
well as per-cell source-unit cursors. This enables an individually tall row inside
a connected span without moving ownership into the renderer/widget. See
[TABLE-ROW-CONTINUATIONS.md](TABLE-ROW-CONTINUATIONS.md).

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

## Derived direct-cell wrap/fit (SDK 0.19.0)

paragraph_lines accepts optional cell policy. Ordinary paragraphs retain the old
line breaker. No-wrap and fit use one source segment per explicit LF; fitting has
precedence over automatic wrapping. Native fitting scales each chosen line to its
inner inline extent, including glyph advances/offsets, run positions, clusters and
caret stops; font height and authored style/scale remain unchanged. PlacedRun's
inline_scale separately carries the outline matrix factor to Cairo and ink bounds.
A zero-width/empty segment keeps ordinary caret geometry. All source bytes remain
canonical; no character formatting is rewritten to achieve fit.

The renderer consumes the same derived glyph geometry for searchable PDF, raster,
selection/carets and invalidation. The writer compares inline_scale in same_ink.
No-wrap horizontal ink is clipped at its cell frame, while source text is retained.
Rotated direct text uses the same inline policy before quarter-turn projection.
Nested tables keep their own flow/options, and existing continuation units remain
whole lines/child bands. Live default margins resolve before both sizing and flow.

This is a native horizontal-fit profile, not a certification of Word's exact
inter-character fitting algorithm, automatic table noWrap exceptions or DOCX
roundtripping. Unsupported exact/header/rotated split profiles retain their explicit limits;
SDK 0.19.2 extends flexible nested flow as described below.

SDK 0.19.2 reuses the existing row/span paginator recursively for opted-in
oversized nested rows. Natural child units are retained privately; derived flat
fragments keep source IDs, byte offsets and logical heights. No public ABI/model
or conditional v21 checkpoint change; rebuild static consumers. See
[recursive flow contract](TABLE-ROW-CONTINUATIONS.md) for temporary ownership,
conservative packing, Word header-policy differences and remaining limits.

## SDK 0.19.3: shared floating-placement edits

Edit::set_object_placement atomically reanchors/repositions an image or text frame,
including a frame with ordinary table content. It preserves content/pixels/links,
rejects invalid anchors/cycles before changing the draft and keeps equal placement
as a no-op. Existing checkpoint fields suffice; no model value-layout extension.
The installed core consumer exercises the new symbol. Floating layout, square
text exclusion and native controls remain pending; layout_document still rejects
anchored objects. See the [host plan](../../FLTK/typelior/docs/ROADMAP.md#floating-floating-units-shared-foundation-and-delivery-plan).

## SDK 0.20: initial DOCX import/export

Enable TURJAN_BUILD_DOCX for `turjan::docx` and include `<turjan/docx.h>`. `import_docx(bytes)` returns a validated independent checkpoint; `export_docx(snapshot)` returns owned OPC ZIP bytes. Both preserve live documents and expose structured coverage reports; unsupported functional content rejects by default. The separate archive privately reuses MIT pugixml/miniz, with pinned vendored sources and installed notices.

See [the profile](DOCX-PROFILE.md) for mappings, ownership, normalization, limitations and the full source/design map. Typelior tests/docx owns executable roundtrip/corpus tests and explicit Word reference captures. Typelior opens and saves DOCX through its File menu; arbitrary-document fidelity remains open. No canonical value layout or recovery codec changes are required.

SDK 0.20.1 adds `Edit::replace_document` and `DocxOptions::first_id` so a host can open a file into its live document as one undoable edit; see [the contract](DOCX-PROFILE.md#opening-into-a-live-document).

## D2 preservation and file association (SDK 0.20.2)

Replacement notifications survive Undo/Redo and grouped history. Typelior uses them to require Save As across Open history boundaries, while ordinary edits retain their file association. Save rejects a changed snapshot after modal approval before writing. DOCX conversion retains narrow/equal saved grids and distinguishes actual RGB fallbacks from unresolved theme colors. Canonical state and recovery versions are unchanged; rebuild consumers with the updated Change header. Qualification is recorded in Typelior QUALITY.md.

## Modern table-width increment (SDK 0.20.3)

Native layout and DOCX export share the containing-text percentage basis, without
subtracting table indentation or adding cell padding. Export selects mode 15;
legacy percentage import is an explicit unsupported decision. No authored value,
checkpoint, widget API or external dependency changes. Source designs and the
DOCX profile explain ownership; Typelior ROADMAP/QUALITY retain qualification and
remaining outer-border differences.

The stateless shared rule is [table_measurement.h](../src/table_measurement.h.design.md);
[layout](../src/layout.cpp.design.md) and [DOCX table export](../src/docx_tables.cpp.design.md)
consume it without adding application policy or a second model.

## DOCX preservation increment (0.21)

style.h/style.cpp and named_styles.cpp own validated heading/body outline values
and inheritance. docx_properties.cpp maps w:outlineLvl; docx_document.cpp suppresses
redundant direct outlines while retaining style/body overrides. docx_tables.cpp
reports sparse grids as unsupported rather than corrupt. layout.cpp uses shared
rotated-cell wrapping for measurement/render/hit. Typelior owns conditional
checkpoint v22, original-file protection and local supplied-document/PDF probes;
none of those host responsibilities enters the engine.

## Mixed selection authority

[block_selection.cpp](../src/block_selection.cpp) owns common-story structural
bounds and atomic replacement. text_editor.cpp routes editing/formatting through
those bounds; table_selection.cpp reuses recursive source-order text/paragraph
projection. layout.cpp projects visible paragraphs/cells in one retained-geometry
pass. No model copy, GUI, clipboard or recovery dependency enters the core.

Contextual paragraph geometry (SDK 0.23) is derived by the private
[paragraph_spacing.h](../src/paragraph_spacing.h.design.md), consumed by layout.cpp
and retained as measured CellUnit spacing for table_pagination.cpp. No authored
values or host UI enter that helper. See shared ADR 099 and Typelior QUALITY.

## Hyperlinks

hyperlinks.cpp is a core-only semantic metadata module; hyperlink_internal.h supplies private slice/insert/erase/join projection to document.cpp. No FLTK/URI launcher is linked. DOCX adapters own relationships, Typelior owns user workflows and URI policy.


## Single-level numbering

[numbering.cpp](../src/numbering.cpp.design.md) owns definition validation, atomic
membership commands and derived labels. [docx_numbering.cpp](../src/docx_numbering.cpp.design.md)
owns used-level XML mapping and optional export parts. layout.cpp paints generated
labels through existing runs; TextEditor supplies ordinary list item interaction.
No numbering module depends on FLTK, recovery storage or a GUI event loop.

## SDK 0.26 ligature flow

The existing character-format pipeline owns LigatureMode and optional inheritance.
layout.cpp projects resolved values into RunProperties; shaping.cpp reuses HarfBuzz
feature selection and retained cluster/caret geometry. docx_properties.cpp maps
only the exact Word 2010 extension namespace and retains explicit loss reporting.
No new shaping/render engine, dependency, widget or parallel formatting state is
introduced. See API.md, DOCX-PROFILE.md and Typelior's ligature tests/QUALITY.

## Endnote ownership prerequisite (SDK 0.27)

Endnotes now have distinct appended object/story enum roles. Existing canonical
collapsed bookmark attachments, UTF-8 note stories, history and deletion closure
are reused unchanged; no second note registry or text copy exists. Both note kinds
reject floating placement. Host model/recovery tests cover distinct roles, body
reference movement, independent editing, deletion/Undo and invalid cycles. Note
numbering/markers, pagination, UI contexts and DOCX mapping remain unimplemented;
strict file/render gates are not weakened. See API.md and ADR 103.

## Source-addressable notes (SDK 0.28)

structure_edit.cpp inserts/removes the owned U+FFFC atom and note graph; structure.cpp
validates one exclusive owner and resolves editing_boundaries. document.cpp source
erase removes note ownership first, then projects one ordinary erase. TextEditor
and block-selection endpoint validation share the same boundaries; mixed deletion
skips preliminary inline removal to preserve source intervals. Registry lookup uses
local anchor ID sets, not a persistent secondary index. Character formatting and
all source transforms retain the existing UTF-8/immutable/history authority.

The host owns v28 recovery and synthetic model tests. There is no new runtime
library, widget, URI or clipboard adapter. Rich note clipboard, actual inline
paint/numbering, note-body editing contexts and DOCX mapping remain explicit gates.
See API.md, STORIES.md and writer ADR 104.

## Note policy / reference projection

[notes.h](../include/turjan/notes.h.design.md) and
[notes.cpp](../src/notes.cpp.design.md) own policy validation/editing and derived
body-order labels/appearance. [docx_notes.cpp](../src/docx_notes.cpp.design.md) maps
effective global/single-section policy through existing XML facilities. Geometry,
body-marker/separator mapping and native note contexts remain separate gates.
The editor uses managed hit queries to keep special reference appearance out of
ordinary text inheritance. Recovery remains host-owned (conditional v29).

## Shared endnote flow

[note_layout.h](../src/note_layout.h.design.md) and
[note_layout.cpp](../src/note_layout.cpp.design.md) construct job-local admission,
source-order blocks/owners/spacing and generated marker inputs. layout.cpp threads
that context through body/table/intrinsic shaping and ordinary paragraph pagination.
render.cpp distinguishes real cells from note stories and consumes the same retained
glyph/rule output. TextEditor supplies independent note text contexts; no second
buffer, counter cache or history owner exists.

## Footnote page allocation (SDK 0.31)

[footnote_layout.h](../src/footnote_layout.h.design.md) defines one job-local queue;
[footnote_layout.cpp](../src/footnote_layout.cpp.design.md) reserves page space,
keeps feasible note starts and drains original source lines across footer pages.
layout.cpp measures through the existing paragraph engine and trials main-text
keep chains/table bands before placement. NoteFlow shares both note kinds' labels
and prefixes; only endnotes append to body block order. The existing renderer and
TextEditor consume retained story IDs, without new source buffers or persistence.


## Managed DOCX notes (2026-12-10, SDK 0.32)

DOCX read_notes/note_reference/read_note_bodies reuse the canonical source graph and paragraph converter; Writer emits real parts with part-local links. Optional NoteMarker is authored appearance, persisted by the host in conditional v30. notes.cpp supplies pure outbound/return navigation; no second text/numbering authority exists.


## Repeating headers and inline pictures (SDK 0.33)

```mermaid
flowchart LR
    OPC[DOCX header and image parts] --> Read[docx_images + existing paragraph reader]
    Read --> Graph[DocumentState header story + owned image atoms]
    Graph --> Edit[TextEditor and atomic history]
    Graph --> Flow[layout_document header lines and image metrics]
    Flow --> Geometry[LineBox source carets + InlineImage]
    Geometry --> View[fltk-writer shared native views]
    Geometry --> Paint[Cairo raster/PDF + weak image cache]
    Graph --> Write[DOCX header relationships + lossless PNG]
    Graph --> Recovery[Typelior conditional v31]
```

[docx_images.cpp](../src/docx_images.cpp.design.md) owns expanded-name DrawingML,
header relationship/type validation and resource emission. [docx_jpeg.cpp](../src/docx_jpeg.cpp.design.md)
contains the private JPEG-only adapter. LodePNG/stb are optional DOCX implementation
sources; core holds decoded immutable pixels only. `ensure_header` and `insert_image`
reuse normal edit publication/history. The bound default header is independently
editable source, measured once and repeated as geometry. Body Select All excludes
it; native header Select All stays local. Header/ribbon integration, two-window
input, installed layout/recovery and independent hostile OPC fixtures live in
Typelior. Detailed decisions and scope: writer ADR 109; delivery evidence: Typelior
ROADMAP and QUALITY.


## Current memo compatibility graph (SDK 0.34)

First/default header bindings and header-owned page frames reuse ordinary stories,
paragraphs, image atoms, text editing and immutable history. Final body pagination
chooses a header variant and evaluates page fields per occurrence. Page-frame
clipping/hit testing and mathematical rules use retained physical geometry in the
same Cairo screen/PDF painter. No separate widget, cached PDF image or opaque
source-XML persistence authority exists.

Canonical math/image objects own no child story; ownership deletion distinguishes
them from note/frame objects. Field atoms share editing-boundary and source-slot
validation without entering note counters or footnote allocation. Header capacity
is recomputed when advancing to a differently reserved page, including footnote
continuations. Authored keep-next chains through all rows act as derived fitting
table keeps without inventing a persistent table property.

See [the current DOCX profile](DOCX-PROFILE.md), [math ownership](../src/math.cpp.design.md),
[frame interchange](../src/docx_frames.cpp.design.md) and shared writer ADR 110.


## Long-book section and page-story modules

`Paragraph::section_end` and `DocumentState::final_section` own typed section
properties. Independently owned footer stories remain normal editable paragraphs.
[docx_sections.cpp](../src/docx_sections.cpp.design.md) maps section/footer OPC;
[docx_frames.cpp](../src/docx_frames.cpp.design.md) maps modern/legacy rectangles.
[page_stories.cpp](../src/page_stories.cpp.design.md) composes final repeated
headers/footers and anchored frames from the body paginator's physical placements.
This preserves one paragraph shaper, glyph/caret model and screen/PDF pipeline.


## Structured report module boundaries

[docx_sections](../src/docx_sections.cpp.design.md) owns inherited page-part bindings;
[docx_controls](../src/docx_controls.cpp.design.md) maps typed local SDTs, including
whole-cell wrappers; [docx_indexes](../src/docx_indexes.cpp.design.md) maps spanning
TOC ranges and preserves nested scalar fields. [docx_table_styles](../src/docx_table_styles.cpp.design.md)
selects bounded Office condition layers for direct appearance materialization.
[field_layout](../src/field_layout.cpp.design.md) wraps standalone display caches
without inventing source offsets; [field_pagination](../src/field_pagination.cpp.design.md)
projects final PAGEREF values for the bounded pagination loop. None owns host paths,
widgets, external bindings or a second canonical text/shaping model.

## Column flow ownership

[docx_columns](../src/docx_columns.cpp.design.md) converts standard section column
metadata. [column_layout](../src/column_layout.cpp.design.md) coordinates bounded
last-page balancing and horizontal geometry translation. layout.cpp retains one
ordinary paginator and source story; PageSetup owns authored values, LineBox owns
derived text-column identity. The widget consumes this shared input geometry.


Scientific documents reuse typed engine MathNode boxes and offline linked-image geometry. docx_fonts owns standard font-alternative metadata, the host FontCatalog owns actual OS choice, and conditional checkpoint v36 retains it. No widget-specific formula/XML logic is added. See writer ADR 114 and the consolidated ROADMAP/QUALITY for scope and measured acceptance.


Margin sidebars reuse engine frame_layout for physical origins and bounded anchor-page convergence, with docx_drawing_color normalizing package theme appearance. Typelior owns conditional recovery v37 and qualification; the widget consumes retained geometry. See ADR 115 and the consolidated ROADMAP/QUALITY.

- [Published registry positions](../src/document_index.cpp.design.md) keep immutable source lookup separate from mutable drafts.
- [Bounded worker measurements](../src/paragraph_cache.cpp.design.md) reuse exact eligible paragraph geometry and preserve source IDs.

- [DOCX source positions](../src/docx_positions.cpp.design.md) groups immutable source endpoints/objects once per standard export.


## Immediate input path (SDK 0.41)

`TextEditor::insert/erase` -> private `Document::replace_inline` -> shared registry
storage and fixed-write-set validation -> `LayoutSession` -> fresh paragraph
shaping or existing paginator restart checkpoints -> immediate current result ->
writer observers -> changed physical tile strips. General commands retain full
graph validation and cancelled/coalesced worker flow.

[SharedVector](../include/turjan/shared_vector.h.design.md) documents COW storage
and borrowed-reference rules; [local patching](../src/layout_patch.cpp.design.md)
and [flow checkpoints](../src/layout_flow.h.design.md) describe the two exact
layout reuse paths. [Renderer](../src/render.cpp.design.md) owns bounded ink
measurement/culling; widgets own physical pixels and UI-thread paint.


[ParagraphRegistry](../include/turjan/paragraph_registry.h.design.md) shares standard
256-reference blocks between canonical
revisions. Ordinary typing copies only the root block references and the affected
block, retaining unchanged immutable paragraph objects (UTF-8, spans and styles).
Its iterators are random access, not contiguous. Structural insertion/erasure
remains linear. SharedVector separately shares metadata and derived page/line
payloads; no persisted data format changes. The current latency qualification targets the supplied
ordinary one-column body/table profile; fields, notes, lists and complex section
flow continue through the established worker path.

## Floating table placement (SDK 0.42)
`structure.h` defines optional TablePlacement; `structure_edit.cpp::move_table` reorders the real body block without replacing cell owners. `layout.cpp` reuses recursive table measurement, registers exclusions and emits actual rows/cells/lines before normal numbering/clipping/borders. `frame_layout.cpp` resolves implicit body-block anchor pages through the existing bounded convergence loop. `layout_patch.cpp` conservatively disables local repair for these dependencies. `docx_tables.cpp` maps numeric margin placement to real tblpPr XML. The host owns file/recovery policy; see writer ADR 119 and the shared roadmap for limits.

## Word-confirmed import corrections (SDK 0.42.1)
docx_document.cpp resolves OPC main-part Override/extension Default and interprets
w:t xml:space before canonical offsets; docx_package.cpp supplies the reserved XML
namespace binding. Typelior owns pinned public inputs, strict campaign failures
and narrow Word-capture receipts. Corpus gaps remain implementation work rather
than expected-unsupported compatibility passes; see writer ADR 120.
