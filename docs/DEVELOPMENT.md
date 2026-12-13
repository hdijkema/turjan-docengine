# Build and package development

CMake >= 3.24 and C++20 are required. Core uses utf8proc >= 2.12 and threads.
Normal configuration downloads nothing and enables no GUI language/toolkit.
SDKs are explicitly provisioned with CMAKE_PREFIX_PATH or package DIR variables.
The local utf8proc hints cover workspace and shared dependency directories.

```bat
cmake -S . -B build/core -G "Visual Studio 17 2022" -A x64
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
cmake --install build/core --config Release --prefix build/install-core
```

Options TURJAN_BUILD_SHAPING, TURJAN_BUILD_LAYOUT and TURJAN_BUILD_RENDERER default
OFF. Renderer implies layout, which implies shaping. Set TURJAN_BUILD_RENDERER=ON
for full headless output and supply HarfBuzz, FriBidi, UniBreak, FreeType and Cairo.
FriBidi_ROOT/CAIRO_ROOT identify the qualified static SDKs; other packages use the
normal prefix/DIR mechanism. Source/data qualifications retain their original pins.

The Windows full SDK currently lives in build/install-full; the minimal SDK in
build/install-core. tests/consumer independently consumes only installed headers
and exports. Core from the full SDK is configured with every optional dependency
disabled to prove package isolation. Typelior hosts the model/editing/structure,
shaping, layout/PDF, native viewport and recovery integration/reference scenarios.

The shared libunibreak standalone wrapper now lives in cmake/libunibreak; its
explicit upstream source is unchanged. Reconfigure caches whose source home moved.
No generated source or fixture is a maintained engine implementation.

Every maintained source/CMake/header has an adjacent design. [MODULES.md](MODULES.md)
links their responsibilities and contracts. Windows/MSVC is qualified so far;
other platforms, all-open compiler distribution, clean-machine packaging and
representative long-document performance remain release gates.

## Extraction evidence

Windows x64/MSVC Release: minimal and full engine contracts 1/1 each, isolated
installed core 1/1 with optional discovery disabled, independent widget contracts
2/2 and legacy consumers 1/1 each. Typelior source and installed app suites pass
9/9 each; model 3/3, shaping 1/1, layout/PDF 5/5 and native viewport/input 3/3.
The immutable synthetic pre-extraction SQLite fixture preserves all 1,389 canonical
bytes on decode/re-encode. [Current progress](../../FLTK/typelior/docs/ROADMAP.md#stage4-phase-41-progress---initial-editor-and-typelior-application)
records exact scope/remaining limits. The original standalone Unicode wrapper cache
was reconfigured to its new source home and passes 6/6.

## Character SDK 0.2 migration

Rebuild/install core and full SDKs, then rebuild writer and all Typelior consumers.
The public Paragraph/TextEditor native layouts now include character spans/pending
state; find_package requires 0.2. No normal configuration fetch or new external
library is added. Standalone core still discovers no shaping/renderer/FLTK package.
Feature qualification remains in Typelior's eight core-only model tests, mixed-
character layout/PDF fixtures, native input/repaint and SQLite recovery tests.
See the [public API](../API.md#character-formatting-sdk-02) and
[format module](../src/character_format.cpp.design.md).

SDK 0.2 character-format qualification: core/full contracts pass 1/1 each and an
installed core consumer passes 1/1. Typelior owns feature coverage: model 8/8,
layout/independent PDF 9/9, native input/repaint 4/4 and source/installed app 14/14
each on Windows/MSVC Release. Its frozen legacy checkpoint remains exact and new
spans roundtrip through payload v3. No new runtime dependency was introduced.

Managed paragraph styles now use SDK 0.3: optional-property base inheritance,
validated stable definitions, linked resolved paragraph caches and next-style on
Enter. Updates/history/explicit boundaries remain canonical; GUI/storage stay in
Typelior. See [API](../API.md) and the
[decision](../../FLTK/fltk-writer/docs/adr/043-managed-paragraph-styles.md) for exact inheritance/compatibility limits.

SDK 0.3 qualification passes on Windows/MSVC Release: core/full contracts and an
installed core consumer 1/1 each. Typelior-owned feature suites pass model 9/9,
layout/PDF 9/9, native 4/4 and source/installed app 15/15 each. Rebuild static
consumers consistently; the installed app was also qualified after --clean-first.
No Word/platform/performance equivalence is inferred.

## SDK 0.3.1 font qualification

Rebuild/install full and core SDKs, then static writer/Typelior consumers. Source/
installed app suites pass 17/17 each, model 9/9, layout/PDF 9/9, native 4/4 and
engine core/full plus installed core consumer 1/1 each on Windows/MSVC Release.
OS-font tests live in Typelior; normal engine configuration remains offline and
core-only package discovery acquires no shaping/render/GUI dependencies. Existing
relocated build directories still report MSB8028; no new C++ warnings were found.

## SDK 0.3.2 synthesis qualification

Windows/MSVC Release: app source/installed 17/17 each, layout/PDF 9/9, native 4/4
and engine core/full plus installed core consumer 1/1 each pass. Synthetic
regular-outline/actual Century PDF checks and native captures pass; no new C++
warnings were found. Existing relocated-build MSB8028 warnings remain.

Static consumers rebuild for new explicit FontFace synthesis inputs. Previous
constructors retain their symbols/behavior; authored formats remain unchanged.
Typelior owns forced pinned-font fallback and actual Century tests, actual Home
B/I callbacks, PDF Unicode/embedding/point size/italic-matrix and raster evidence.
The core remains GUI/OS independent; no dependency/version download is introduced.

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

## Paragraph pagination (2026-12-03)

SDK 0.8 adds real keep-with-next, keep-lines and two-line widow/orphan rules, shared canonical page geometry, optional inherited flags and conditional host v9 recovery. See [policy, API and limits](PARAGRAPH-PAGINATION.md). Word comparison and large-book/incremental qualification remain open.

## Additive table commands

SDK 0.8.1 adds indexed/current-cell band deletion with unchanged canonical value
layouts and persistence fields. Tests remain in Typelior's core-only table suite;
the installed engine consumer resolves both new Edit methods. See
[API](../API.md#table-band-deletion-sdk-081-2026-12-03) and
[implementation](../src/structure_edit.cpp.design.md).

## Preferred table widths (2026-12-04)

SDK 0.9.0 adds authored preferred column widths and recursive structural minima,
shared by layout/hit/raster/PDF. Static consumers rebuild for the appended Table
member. See [model, commands, geometry and limits](TABLE-WIDTHS.md).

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

Windows SDK 0.10.1 qualification: installed core consumer 1/1; Typelior five
affected model/recovery cases plus remaining 22 source cases pass; installed
layout/PDF regression 16/16. No merged-cell or non-Windows claim is added.

## Cell spans, merge and split (SDK 0.11)

Canonical unique cell owners now carry explicit coverage when merged. Atomic merge,
split/refinement, band edits, tracked selections and common layout/ink/PDF use the
same topology. Rebuild static consumers for changed public layouts. See
[ownership, API, algorithms, persistence and limits](TABLE-SPANS.md).

## B.2 table split/join (SDK 0.11.1, 2026-12-04)

`table_split_allowed(table, row)` accepts interior row boundaries untouched by
vertical spans, within the 64x64 authoring profile. `Edit::split_table` retains the
upper table ID and creates a lower table ID, copying physical column preferences
and all current TableProperties. Unique cell stories move to the lower owner and
spans rebase; paragraph, nested-table, image, bookmark and field IDs stay intact.
The parent story gains one fresh empty paragraph between the two table blocks.
A live caret first registered in that paragraph undoes to the lower first direct
paragraph. Split across a vertical span rejects atomically; split that cell first.

`table_join_candidate(state, first)` resolves only the following table in the same
ordered parent story. It accepts directly adjacent blocks or exactly one empty,
unreferenced paragraph. It refuses a paragraph with bookmarks/fields/attachment
anchors, reserved paragraph 1, or the only direct paragraph in the parent story.
Column counts, the exact preferred-width vector (including automatic versus
explicit) and every current table property, including title/description, must
match. Combined rows cannot exceed 64. `Edit::join_tables(first)` retains the first
ID, moves lower owners/spans into it, retires only the second table record and
eligible separator, and maps separator carets to the lower first direct paragraph.
Nothing is concatenated/recreated as text. Undo restores exact ownership and gap.
Future header/row properties must participate in this compatibility policy.

TextEditor and fltk-writer expose split/join. Split uses the first selected row,
or the caret cell's anchor row. Structural endpoint registrations resolve the
current common table owner after split/join, including another editor. Endpoints
in different resulting tables are temporarily inactive, and become valid again
on Undo. Native readonly guards remain with fltk-writer. The host preflights
layout privately before invoking one view command; engine edits remain GUI-free.

No new persistence field is necessary: ordered story blocks, table records, cells
and v12 spans already encode the result. Conditional older byte profiles and the
SQLite schema stay unchanged. Current layout/PDF runs use the same owned blocks;
a split introduces the ordinary separator's vertical space, and joining recovers
the original geometry. Word equivalence is qualified only for recorded synthetic
cases, not arbitrary DOCX or pagination.

## SDK 0.12: vertical cell alignment

See [cell metadata, edit/editor API, layout and limits](../API.md). Rebuild all static clients for the changed Story layout. Engine state/layout remain independent of FLTK and host persistence.

## SDK 0.13: row height and visible geometry

See [row values, edit/editor scope, clipping and limits](../API.md). Rebuild all static consumers for Table/LineBox/LayoutCell layouts. Row state, history and geometry remain canonical; no FLTK or SQLite dependency is added.


## Table sizing and appearance (2026-12-04)

SDK 0.14 extends existing cell/table editing, layout and Cairo output with parent-relative widths, physical margins, logical row geometry and shared border/shading styles. Rebuild all static consumers after these public struct additions. Host-owned tests remain in Typelior.


## Cell text orientation (2026-12-05)

Cell orientation does not add a font engine or UI dependency. Existing shaping feeds canonical quarter-turn geometry; Cairo and writer consume it. Headless/independent PDF/native integration qualification remains host-owned in Typelior. New public struct fields require rebuilt SDK 0.15 clients.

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

Nonfinal span pages fill the remaining body by growing their last flexible logical
row. This permits whole units to consume otherwise wasted slack, particularly a
nested row with repeat headers. First-group lookahead computes the minimum feasible
group without forcing that fill. Final pages grow only for terminal tails.

## Vertical alignment increment (SDK 0.18.4)

CellFlow caches authored leading spacing and vertical alignment. origin normalizes
whole-cell measured slack; break decisions use natural extents. place_cell applies
center/bottom spare space after the physical frame is known and moves all chosen
nested geometry/header occurrences together. Single rows plan first, then emit;
spans reuse that emission. Exhausted owners retain aligned endpoint caret geometry.
Intact measurement, logical sizing and canonical IDs/bytes remain authoritative.
See TABLE-ROW-CONTINUATIONS.md and writer ADR 086 for contracts and Word evidence.

SDK 0.18.5 behavior is qualified by Typelior's span_row_fragments (50/600 lines,
minimum-only tails, nested headers), independent PDF and native span_flow tests.
The authored graph and conditional v20 checkpoint remain unchanged; all static
consumers must rebuild. Oversized atomic child bands/rotated outer continuations
remain guarded; do not broaden can_split_row without complete source/hit/PDF proof.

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

Model options are engine-owned. Host dialogs never persist derived inline_scale;
SDK static render/view consumers must all be rebuilt after this model/layout ABI change.

SDK 0.19.1 reuses cluster tracking for short cell-fit expansion. Host reference
instrumentation captures synthetic Word cases separately, then uses reviewed JSON
observations and offline native/PDF checks. See Typelior's dated architecture
report for component boundaries, exact compatibility scope and remaining gaps.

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

## SDK 0.21 consistency

Rebuild engine, writer 0.2 and host consumers together after the public outline
value extension. Installed core, DOCX, layout/renderer and viewport consumers must
use matching headers/libraries. Owned synthetic outline/rotated-cell tests run
without Word; supplied private corpora are explicit local inputs only.

## Mixed selection SDK 0.22

Rebuild writer 0.3 and all static consumers after TextEditor growth. The core-only
Typelior block-selection regression checks exact source text, partial boundaries,
atomic structure replacement and independent view/history contracts. The native
viewport regression retains the original failing Ctrl+A case and exercises actual
mixed pointer dragging/theme paint. Selection scope changes no checkpoint/DOCX
wire data. Long-document input/performance and richer clipboard fidelity remain
explicit qualification gates.

## Peer-height rotated frame qualification, SDK 0.22.1

Layout first measures row content, then reflows eligible direct rotated paragraphs
inside larger resolved row frames. table_content_widths consumes the same columns.
The host owns seven synthetic production-DOCX/PDF fixtures, source-hashed actual
Word column-break observations and optional local supplied-file campaigns. Rebuild
static consumers; public types and DOCX/checkpoint wire data are unchanged. See
src/layout.cpp.design.md for the retained automatic-height and alignment limits.

## Compact rotated auto-row qualification, SDK 0.22.2

An owned short DOCX already captured by Word 16.0.20625 is now a source-hashed
fixture in Typelior. The previous installed engine fails its 300-twip inline-span
assertion; the compact non-overflowing trial produces the five observed Word
columns, with the original margins. The seven peer-height controls retain their
column/baseline evidence. Explicit minimum/exact, counterclockwise and long-text
fallback probes complement production DOCX reimport. See the shared ROADMAP and
QUALITY for Windows/source/installed qualification and remaining differences.

## Signed paragraph sides, SDK 0.22.3

The old strict importer rejects an owned -142/-284-side, 72-twip hanging input.
The new reader retains values and core validation admits them. Independent direct/
named ZIP/XML export/reimport, malformed numeric rejection, canonical margin hit
origins, host history/recovery and actual cm-based dialog acceptance qualify the
change. Ordinary page/table margin rules and unsupported diagnostics remain.

## Contextual layout and ABI (SDK 0.23)

Model/header, named overlay, DOCX properties and body/cell/rotated/AutoFit/fragment flow now share contextual_spacing. src/paragraph_spacing.h is private layout arithmetic; no GUI dependency enters the engine. Tests live in Typelior installed layout, DOCX and model/native consumers. Rebuild all static consumers; older aggregate object code cannot be mixed with these headers.

## Semantic link ownership

hyperlinks.cpp/hyperlink_internal.h own validation and COW text projection. document.cpp installs metadata alongside each text primitive; structure validation and restored checkpoints validate canonical ranges. DOCX keeps relationship state private and emits target strings only on export. Engine 0.24 grows Paragraph; layout/renderer still consume the same source and visible character formatting.


## Simple list data flow (SDK 0.25)

Host command -> Edit::add_list/set_paragraph_list -> immutable Paragraph/ListDefinition
-> list_labels reading-order projection -> first-line generated PlacedRuns -> existing
Cairo ink/raster/PDF. TextEditor uses the same canonical primitives for Enter and
Backspace. DOCX numPr/numbering.xml and host recovery v25 retain counter identity;
there is no widget-side text prefix or list cache. See numbering.cpp.design.md,
docx_numbering.cpp.design.md and shared ADR 101. Full chapter/style-linked numbering
and RTL lists remain outside the initial profile.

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

## SDK 0.29 note policy

Core adds notes.cpp and installs notes.h; DOCX adds docx_notes.cpp. No normal build
adds/downloads a dependency. DocumentState grows by compact NoteSettings, requiring
rebuilt static consumers (writer 0.11). The immutable graph remains authoritative;
derived numbering uses local maps and optional revision-bound page occurrences.
Policy mapping does not enable note rendering or note-part import. See API,
DOCX-PROFILE, STORIES and ADR 105 for semantics and qualification boundaries.

## Endnote rendering/editing increment (2026-12-10)

SDK 0.30 admits the bounded managed endnote profile through the existing optional
layout/renderer targets. A private NoteFlow reuses source-order labels and original
story paragraphs; atomic generated glyphs remain tied to original U+FFFC positions.
Default note prefixes/separators have derived geometry only. Intrinsic table fitting
uses the same reference widths. Table clipping tests the actual story role.

The core editor now accepts owned note paragraph contexts. Writer 0.12 scopes native
navigation/selection to those stories. Actual DOCX note parts, footnote page flow,
authored body-marker/separator details and rich clipboard remain gates. No recovery
schema, runtime dependency, network download or new widget is introduced.

## Footnote rendering/editing increment (2026-12-10)

SDK 0.31 adds the private FootnoteFlow allocator to the optional layout target.
Managed footnotes share canonical labels, paragraph shaping, glyph/source mapping,
history and rendering with endnotes. Main flow reserves footer space before
placement; original note lines continue in order. Short notes stay with references
when feasible, while impossible co-located starts relax later starts. Whole-table,
header/data and paragraph keep trials include note costs. Reference-bearing table
bands stay intact; oversized bands reject. Long carry drains before table/endnote
continuation. These bounded policies do not assert Word-equivalent pagination.

Writer 0.13 requires SDK 0.31; source and installed host consumers rebuild together.
No public aggregate, authored property, checkpoint version or dependency changes.
Actual footnote/endnote DOCX parts are the next joint file gate. Page counters,
note tables, authored marker/separator fidelity and broad bidi/hidden profiles
remain open. See MODULES, source designs, writer ADR 107 and host QUALITY.


## Managed DOCX notes (2026-12-10, SDK 0.32)

SDK 0.32 / writer 0.14 map managed footnote/endnote paragraph parts through existing pugixml/miniz conversion. NoteMarker enlarges AnchoredObject, so static consumers rebuild. Strict OPC/source ownership, standard rule templates and independent two-cycle qualification replace the former blanket note-part rejection. Custom templates/marks and note tables remain explicit limits. Note navigation is pure source resolution; Typelior owns localized context actions and conditional v30 recovery. No new dependency or SQLite schema.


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
math variants remain explicit limits in [DOCX-PROFILE](DOCX-PROFILE.md).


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


## Scientific formulas, square images and font alternatives (SDK 0.38)

Standard OMML fractions, superscripts/subscripts, indexed roots, arrays and display
containers are retained as bounded typed MathNode values. HarfBuzz MATH constants
and vertical variants drive generated outline/rule placement; a formula still owns
one source atom and existing set_math/history operations. No image flattening or
arbitrary retained XML is used. Full visual equation authoring, alignment points
and glyph assemblies beyond available variants remain separate capabilities.

Linked pictures without embedded pixels retain an inert External image URI and
physical geometry. A neutral offline placeholder reserves square/largest wrapping;
the engine never fetches the link or serializes invented bitmap content. Body
paragraphs choose the largest free horizontal band and reflow page continuations
from canonical offsets. Full-width exclusion behavior remains supported. Other
wrap sides, cached linked images, rotated square wrapping and generalized rich
floating-object combinations still reject or remain unqualified explicitly.

DocumentState.font_alternates retains standard font-table altName policy. The host
prefers a real installed family, otherwise resolves the declared alternative while
preserving the original CharacterStyle/FontBinding identity. This is separate from
font embedding or silent document rewriting. suppress_auto_hyphens is retained
through inheritance/DOCX/recovery; dictionary hyphenation is not implemented.
Inactive form protection normalizes informationally; active protection rejects.
Typelior owns conditional checkpoint v36 and acceptance; writer ADR 114 records
the Make or Reuse Open Source decision and QUALITY records actual test evidence.

The actual Word reference also exposed generic rendering defects: character styles must toggle inherited booleans before direct run properties, ordinary adjacent paragraph distances collapse to their maximum, and empty equation-array rows reserve natural face metrics. These derived corrections leave authored text/styles/amounts unchanged and have independent synthetic regression controls.


## Margin-relative editable sidebars (SDK 0.39)

FrameGeometry.relative_to_margin retains physical coordinates within the anchor
page's margin rectangle; it is exclusive with relative_to_page. Symmetric rectangle
flip_horizontal retains upright text. DOCX preserves both origins/reflection and
explicit noAutofit. Solid theme fill/outline resolves to RGB appearance through a
private HSL helper and reports normalization. Visible effects, arbitrary origins
and unsupported color transforms remain explicit issues.

A page-fixed sidebar can exclude source text before its anchor paragraph. Layout
therefore stabilizes body anchor pages and page fields together through at most
eight immutable trials, seeding exclusions before each pass. Frame ink, source
hits/clips and text flow share frame_origin. Mixed vertical section margins and
two viable simultaneous wrap bands are outside this bounded slice. No source
paragraph is moved or manufactured to obtain a page layout.

DocumentState.auto_hyphenation survives standard settings and conditional Typelior
recovery v37, separately from paragraph suppress_auto_hyphens. Dictionary-selected
breaks are not yet implemented; retaining the Word setting does not imply matching
its automatic hyphenation or exact pagination. Existing font/shaping/Cairo/pugixml
components are reused without a new dependency. See writer ADR 115 and the shared
ROADMAP/QUALITY for actual Windows qualification and remaining reference limits.


## Large-document resources and editing (SDK 0.40)

```mermaid
flowchart LR
    Edit[Owner: atomic Edit] --> Validate[Validate and seal immutable indexes]
    Validate --> Snapshot[Publish snapshot and history]
    Snapshot --> Worker[Worker: exact paragraph measurement reuse]
    Worker --> Flow[Complete pagination and table geometry]
    Flow --> Publish[Current-revision publication]
    Publish --> View[UI: changed tiles and caret]
```

Published documents use immutable owner-checked registry indexes; mutable copies
fall back until publication. Core history shares unchanged position maps. DOCX
resolves valid PNG/JPEG binary resources by complete decoder validation and shares
one decoded image per package part. Export/recovery preserve independent picture
placements while retaining one immutable pixel resource. Typelior checkpoint v38
adds backward resource references and identity-checked paragraph appearance tails;
older feature sets retain v1..37 encoding.

Paragraph solid fill and automatic before/after flags retain style inheritance and
explicit false overrides. Native automatic spacing uses a one-em HTML default;
Word compatibility-specific automatic spacing and patterns are not claimed.
Line backgrounds share canonical clips, rotations and screen/PDF paint.

Each LayoutSession worker owns bounded natural paragraph measurements, keyed by
exact source/style/span/context values and fixed font/options resources. Equal
paragraph content may share a representative while output keeps every canonical
ID. Fields, markers, object atoms and float-band continuations bypass reuse. Font
replacement clears the cache. Public uncached layout remains the independent
reference; the current worker still performs complete page flow. Incremental page
reflow and transaction validation remain future optimizations.

Private document qualification and actual Windows timing limits belong in the
shared ROADMAP/QUALITY; see writer ADR 116 and adjacent index/cache designs.

## Structural preflight measurement reuse (2026-12-13)

LayoutSession::preview now reuses the ordinary result's frozen natural measurements
in a private cache, with exact rebinding for validated detached paragraph owners.
It still runs full graph validation and complete placement using the current
immutable font/options generation. Worker caches remain private; candidate
results never publish. Pending/no-trace sessions fall back to cold computation.
See layout_session.cpp.design.md and paragraph_cache.cpp.design.md for ownership,
failure behavior and the retained structural cost. Public layout_document remains
the independent uncached reference. No public type or serialized format changed.

## Floating table admission
Source move/placement is one atomic edit with stable cell identities. A native gesture first edits an isolated checkpoint and fully paginates it; only a feasible candidate is applied to the live expected revision. Full pagination uses the existing table bands and square wrapping, with anchor-page convergence derived from body source order. No persistent layout cache/anchor page enters source. Conditional host recovery v39 and DOCX tblpPr retain placement. The initial single-page fitting profile rejects unsupported footnote/column/section/overlap cases explicitly; it does not claim complete Word floating-table fidelity.
