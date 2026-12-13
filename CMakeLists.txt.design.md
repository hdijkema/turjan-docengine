# Independent engine build/export

C++20 core builds without a toolkit. Optional shaping/layout/renderer components
have separate exports/headers and explicit SDK dependencies. No FetchContent,
network or FLTK discovery exists. Core discovery remains isolated in a full SDK.
Minimal contracts live here; Typelior owns integration/reference campaigns.
Package helpers generate turjan-docengine metadata and preserve notices.

## Character-format SDK boundary

The engine API is now 0.2.0 because Paragraph/TextEditor native layouts gained
character spans and view-local typing state. Consumers explicitly request 0.2,
preventing an old SDK from being selected under the same minor version. Rebuild
all static consumers. Core remains independent of GUI/shaping/renderer discovery;
no new dependency, normal-build download or persistent schema is introduced.

Core additionally compiles character_format.cpp and its private mapping header.
Character/layout/native/PDF feature tests remain in Typelior; the engine's compact
contract target remains separate. Source/installed core and full SDKs are rebuilt.

## Style definition SDK boundary

Managed styles change native document/paragraph layout. Consumers require Turjan SDK 0.3 and rebuild statically. Normal configuration remains offline. Typelior owns the new core-only style feature contract; source/installed consumers use the same authority.

## Font-resource SDK update

Static engine consumers now require turjan-docengine 0.3.1 for immutable font
resource replacement/variation inputs. Rebuild consumers consistently; no normal
configuration download or authored/persistent format change is introduced.

## Synthesis resource SDK

Require SDK 0.3.2 for immutable FontSynthesis inputs and rebuild static consumers.
Existing dependency/component discovery stays unchanged; no file format or
normal-build network/download dependency is added.

## SDK 0.4 integration

Appended engine character/shaping/layout/palette structures require consistently
rebuilt 0.4 consumers. Explicit package requirements reject older 0.3 archives.
Typelior's local CSS target includes the flat-scheme source; its installed ribbon
path requires compact-profile 0.3. Normal dependency discovery remains offline.

## Font tab and effect delivery (2026-12-01)

Require rebuilt Turjan SDK 0.5 for appended public character/shaping structures.
Core-only discovery remains independent of GUI, shaping and rendering dependencies; the
optional component requirements of this consumer remain explicit. Normal builds stay
offline.

## Screen sampling (2026-12-02)

SDK 0.5.1 adds PageRenderer PIMPL sampling setters without growing canonical public document structures or changing layout/shaping inputs. Existing static consumers rebuild to pick up rendering defaults. Core remains independent of renderer/GUI dependencies.

## Book typography, SDK 0.6

SDK 0.6.0 appends public character/shaping fields. Rebuild all static consumers; exported optional core/shaping/layout/renderer dependency boundaries remain unchanged. No dependency is downloaded by configuration.

See [complete contract](docs/BOOK-TYPOGRAPHY.md).

## Paragraph/architecture increment (2026-12-02)

SDK 0.7.0 grows public paragraph/line structures; all static consumers rebuild. Optional core/shaping/layout/renderer discovery boundaries remain unchanged.

## Paragraph pagination (2026-12-03)

SDK 0.8 changes ParagraphLayout/ParagraphLayoutPatch with three pagination flags. Rebuild static consumers; no new dependencies or host storage enter the engine.

## SDK 0.8.1

Additive row/column removal methods reuse existing canonical types/ownership maps.
No public structure or serialized field changes. Installed consumers must link
rebuilt core archives when calling these methods; optional components stay separate.

## Preferred table widths (2026-12-04)

SDK 0.9.0 explicitly versions the appended public Table member and new width/
minimum query commands. Core remains separate from optional layout/render targets;
static consumers must rebuild. Persistence versioning stays with the host.

## Structural tables, SDK 0.10 (2026-12-04)

SDK 0.10 versions the appended Table properties and TextEditor structural-selection state. The core target now compiles src/table_selection.cpp; optional GUI/render dependencies remain separate. Installed consumers must rebuild.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

SDK 0.10.1 adds pure logical cell lookup symbols and TableCellAddress, without
changing existing public value layouts or persistence. Existing consumers remain
source compatible; callers of the new symbols require the rebuilt core archive.

## Spanning cells, SDK 0.11 (2026-12-04)

SDK 0.11 compiles table_edit.cpp and versions changed Table/TableCellAddress/LayoutCell layouts. All static clients must rebuild; core still excludes FLTK/storage dependencies.

## B.2 (2026-12-04)

Additive SDK version 0.11.1 includes split/join symbols/eligibility queries. SameMinorVersion package compatibility remains; no public value layout or dependency changes in this patch.

Qualification lives in Typelior: table_topology.cpp, SQLite reopening, native shared views and table layout/PDF cases.

## Vertical cell alignment (2026-12-04)

SDK 0.12.0 adds Story cell alignment metadata and canonical editor/edit methods. Rebuild consumers of all static targets; no new dependencies or optional-component coupling are introduced.

## Row heights (2026-12-04)

SDK 0.13.0 changes public Table/LineBox/LayoutCell layouts and adds row height commands/visible-bound queries. Rebuild static consumers; no new dependencies.

## Table sections 1.2/1.3: sizing and cell geometry

SDK 0.14 public layout/model/API changes require coherent rebuilt static consumers; no new dependencies.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

## Repeated header increment (2026-12-05)

SDK 0.16 exports the changed header occurrence/table metadata ABI; static clients rebuild.

See engine docs/TABLE-HEADERS.md and Typelior [table chapter](../typelior/docs/ROADMAP.md#tables-table-editing-plan) for contracts, qualification and open flow limits.

## Table flow and insertion increment (2026-12-05)

SDK 0.17 changes TableProperties layout; rebuild all static clients.

## Simple row continuation increment (2026-12-05)

See [TABLE-ROW-CONTINUATIONS.md](docs/TABLE-ROW-CONTINUATIONS.md) for the complete
contract. SDK 0.18.0 adds opt-in row split permission and derived continuation/
logical-height fields. The private table_pagination module owns independent
whole-line cell cursors; layout owns measurement, page/header placement and final
border/clip resolution. Default rows remain intact and older source values keep
their semantics. Rebuild installed static consumers; no new dependency is added.

## Cell paragraph links (SDK 0.18.1)

Keep-with-next no longer excludes a direct-paragraph row. ParagraphFlow caches
link flags and endpoints; link_paragraphs reserves feasible chains/successor starts
or a feasible long-paragraph tail. A difference array produces constant-time break
barrier lookups. prefix relaxes links before keep-lines/widow preferences on a
fresh data body when keeping everything is impossible. A terminal link is inert.
row_start_height shares those decisions with header/body lookahead. Existing
source IDs, bytes, ABI and recovery profiles are unchanged. See
engine docs/TABLE-ROW-CONTINUATIONS.md and writer ADR 083 for the exact contract.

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

## SDK 0.18.5

Behavior patch for tall logical rows inside connected span groups and minimum
heights larger than a page. No new dependency, ABI/model or checkpoint change.
Installed/source static consumers rebuild; host owns all new regression cases.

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

SDK 0.19.1 is a behavior patch for Word-observed short fitting; public model/layout structures remain at the 0.19 ABI. Static consumers rebuild.

SDK 0.19.2 reuses the existing row/span paginator recursively for opted-in
oversized nested rows. Natural child units are retained privately; derived flat
fragments keep source IDs, byte offsets and logical heights. No public ABI/model
or conditional v21 checkpoint change; rebuild static consumers. See
[recursive flow contract](docs/TABLE-ROW-CONTINUATIONS.md) for temporary ownership,
conservative packing, Word header-policy differences and remaining limits.

SDK 0.19.3 adds the installed core placement command without changing public
value types or dependencies. Consumers calling the new symbol require 0.19.3;
existing callers remain source-compatible. No new renderer behavior is included.

## SDK 0.20 DOCX component

TURJAN_BUILD_DOCX defaults OFF. When enabled it builds turjan::docx from maintained conversion sources and privately vendored MIT miniz/pugixml sources. C is enabled only for this component. Core and renderer discovery remain independent; installed consumers request COMPONENTS docx explicitly. The archive exposes no private third-party headers, and their notices are installed. No build-time network request occurs. Typelior tests/docx verifies installed consumption without FLTK/font/Cairo discovery.

The project version is 0.20.1 (`Edit::replace_document`, `DocxOptions::first_id`). On MSVC the vendored pugixml/miniz sources are compiled with `/W0` through a per-source property: our `/W4` policy applies to maintained sources, and the upstream code stays unmodified.

## D2 correctness increment (SDK 0.20.2)

SDK 0.20.2 supplies replacement notification metadata and DOCX preservation corrections. All static consumers must be rebuilt with the new public Change header; authored state layouts and checkpoint versions are unchanged.

SDK 0.20.3 changes native/DOCX measurement and explicit compatibility output, without public value-layout or checkpoint changes. The private measurement header is compiled by existing targets; no new library or dependency is introduced.

## SDK 0.21

The outline property grows public style values. Export/package version 0.21.0 and installed-consumer minimum agree; rebuild all linked C++ consumers. Core discovery still excludes DOCX/layout/render dependencies unless requested.

## Mixed selection SDK boundary

Engine 0.22 adds canonical mixed-block selection commands and ordered paragraph
insertion. Writer 0.3 routes document selection/geometry to that authority. All
static consumers rebuild together; recovery/DOCX wire formats are unchanged.
The host adds core-only block-selection contracts and a serial native Ctrl+A/
physical-drag regression without private document fixtures.

## Rotated frame patch package

SDK 0.22.1 corrects private layout and intrinsic-fit behavior without changing
public type layouts or the core/docx ABI. Static layout/renderer consumers must
relink. Package dependencies and offline configuration policy are unchanged.

SDK 0.22.2 carries compact non-overflowing rotated auto-row measurement. The
layout implementation changes; public types, exported targets and dependencies
remain unchanged. Reinstall/relink static consumers to receive it.

SDK 0.22.3 admits signed physical paragraph side indents and preserves them in
DOCX mappings. API types, targets and file schema stay unchanged; relink consumers.

## SDK 0.23 (2026-12-09)

Version 0.23.0 adds contextual_spacing to public layout aggregates. The layout target lists the private paragraph_spacing.h helper. No dependency, language or network policy changes; rebuild core/shaping/layout/renderer/DOCX and all consumers together.

## SDK 0.24 core boundary (2026-12-09)

Hyperlink metadata and COW text projection are compiled in hyperlinks.cpp/hyperlink_internal.h without GUI or new external dependencies. Version 0.24 identifies the grown public Paragraph aggregate; rebuild all core/layout/render/DOCX consumers.


## Single-level lists (2026-12-09)

SDK 0.25 adds core numbering.cpp and optional docx_numbering.cpp. Core stays independent of shaping/UI/DOCX; all consumers must rebuild enlarged document/layout aggregates.


## Ligature SDK baseline

Engine 0.26/writer 0.8 require rebuilt character/shaping aggregates. Host model/native and installed layout/DOCX consumers qualify explicit OpenType policy. The optional layout verification Python additionally supplies FontTools for a renamed generated GSUB test fixture; normal builds never download dependencies.

## Endnote ownership increment (2026-12-09)

SDK 0.27 / writer 0.9 append distinct endnote object/story roles while retaining
all historical enum values. Existing collapsed-bookmark ownership, text editing,
structure deletion, live ranges and Undo remain authoritative. Validation requires
a matching note role and forbids floating placement. Typelior selects checkpoint
v27 only for endnotes, widening enum admission only at that version; v1-v26 bytes
and note-free documents keep their previous profile. DOCX, numbering, layout and
native note navigation remain explicit later gates; no file admission is added.
See ADR 103 and the synthetic typelior-endnote-model regression.

## SDK 0.28 / writer 0.10 baseline

The enlarged AnchoredObject carries managed inline note ownership. Require rebuilt
matching static packages. The host model suite adds typelior-note-reference-model,
covering ordinary and mixed/table selection, Unicode tailoring, history, immutable
readers and conditional v28 recovery. No runtime library/download/widget is added.

## Note policy/appearance increment (2026-12-09)

SDK 0.29 adds notes.cpp to core, docx_notes.cpp to optional DOCX and installs
notes.h. No new dependency or target is introduced. DocumentState gains canonical
NoteSettings, so static consumers must rebuild against matching installed headers.

## Managed endnote profile (2026-12-10)

SDK 0.30 adds private note_layout.h/cpp to the optional layout target, reusing core/shaping/renderer dependencies. Public aggregates and recovery formats are unchanged; installed/source builds expose the same managed-endnote profile.

## Managed footnote profile (2026-12-10)

SDK 0.31 adds private footnote_layout.h/cpp to the same optional layout target.
It reuses existing core/shaping dependencies; no public type, target, authored field
or recovery version changes. Installed consumers must require the new behavior.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

SDK 0.32 enlarges AnchoredObject with optional NoteMarker; writer 0.14 and all static consumers rebuild. The existing DOCX target owns note parts through docx_notes.cpp. No new dependency/target/download is added.


## Default headers and inline pictures (SDK 0.33)

SDK 0.33 keeps PNG/JPEG codec sources private to optional turjan::docx. LodePNG and stb_image are vendored at exact revisions; normal builds never fetch. Third-party notices install with the component; core/layout/renderer do not acquire codec or GUI dependencies.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

SDK 0.34 adds concrete canonical math, private math-layout, DrawingML-frame and OMML interchange sources to their existing core/layout/docx targets. No new external dependency or normal-build network download is introduced.


## Book compatibility increment (Windows profile qualified)

SDK 0.35 adds the independent docx_sections converter and page_stories layout module. Neither requires FLTK or an application I/O dependency.


## Structured-report compatibility (implementation in qualification)

SDK 0.36 adds private docx_controls/docx_indexes/docx_table_styles and field_pagination modules. Core stays independent of FLTK; installed consumers must rebuild for added typed model/retained-page values.


field_layout reuses paragraph_lines for standalone scalar display wrapping, mapping fragments back to one atomic source slot. This private module shares layout/shaping/renderer ownership, not a second display text store.

## Equal-width column delivery

SDK 0.37 / writer 0.19 require rebuilt consumers for authored column metadata and retained input geometry. Column conversion/layout modules remain in the headless engine; independent synthetic model/native/OPC tests remain in Typelior. Normal configuration adds no downloads or dependencies.

SDK 0.37.1 / writer 0.19.1 pin the Word-reference column-flow correction; rebuilt source and installed consumers must use the corrected paginator.


## Scientific document increment (SDK 0.38)

SDK 0.38.0 carries the extended formula tree, retained hyphenation policy and external image field. Consumers must rebuild static libraries/headers together. Existing HarfBuzz MATH support is reused; no new dependency or build-time download is introduced.


## Margin-relative sidebar increment

SDK 0.39.0 adds private docx_drawing_color and frame_layout modules, using existing pugixml/core/layout resources. Public model flags change the static ABI; no external dependency or build download is added.


## SDK 0.40 / writer 0.22

Matching static rebuilds are required for new paragraph fill/spacing and derived publication/measurement data. Engine core owns document_index; layout owns paragraph_cache. Host CTest adds independent repeated-image/paragraph fixtures, cold-versus-cached phase measurement and serial owned native event-to-flush checks. Installed consumers require the same SDK generation; normal configuration adds no downloads.


## Immediate input ABI (SDK 0.41 / writer 0.23)

Matching static consumer rebuilds are required for shared registry/page storage
and private derived flow checkpoints. The installed engine includes shared_vector.h;
local paragraph patching and flow checkpoints remain private implementation modules.
The host adds cold-versus-incremental inline-flow qualification and a test-only
actual-application typing probe with explicit isolated recovery. No new dependency
or normal-build download is introduced.


SDK 0.41 installs ParagraphRegistry with shared reference blocks. Structural
predicate deletion uses its private-rebuild erase_if operation rather than a
contiguous std::vector overload; unchanged paragraph objects remain shared. Core
controls cover block-boundary edits, immutable copies, iterators and foreign aliases.

SDK 0.42 extends the public TableProperties value ABI. Rebuild static consumers with matching headers. Core remains C++20 with no FLTK/application dependency; optional layout/renderer/DOCX facilities retain their existing build boundaries.

SDK patch 0.42.1 corrects OPC content-type fallback and Word text interpretation.
Public ABI and persisted model stay unchanged; 0.42.0 SameMinor consumers remain
compatible after relinking. No runtime dependencies are added.

## Sibling checkout under FLTK
The repository now lives next to fltk-writer and Typelior under FLTK. An additional
utf8proc discovery hint covers the existing C:/devel/dependencies hierarchy from
this extra directory level. Explicit package prefixes/DIRs still take precedence;
configuration stays offline and the engine acquires no GUI dependency. Moved
CMake caches contain absolute paths, so the active full build is recreated fresh
and the previous full tree retained as build/full-before-fltk-move.
