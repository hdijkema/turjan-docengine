# Turjan++ - turjan-docengine

A standalone native C++20 document engine for word processing. It has no FLTK,
application window, clipboard, database or required service dependency.

The initial implemented profile includes canonical UTF-8 paragraphs/stories,
stable identities, styles/page inputs, bookmarks/fields, atomic edits, tracked
ranges, grouped undo/redo and validated checkpoint import. Optional components
provide exact-font shaping, bidi/basic line/page flow, geometry queries, shared
background layout and canonical RGB/PDF rendering. Rich authored topology exists;
rich-object layout remains later work. Optional DOCX I/O now implements the first
strict fixed-grid interchange profile described below.

- **Turjan++** owns the document/command/layout authority.
- **[fltk-writer](../FLTK/fltk-writer/README.md)** owns reusable native editor widgets.
- **[Typelior](../FLTK/typelior/README.md)** owns the word processor, recovery and references.

```cmake
find_package(turjan-docengine 0.3 CONFIG REQUIRED COMPONENTS core)
target_link_libraries(my_application PRIVATE turjan::core)
```

```cpp
#include <turjan/document.h>
turjan::Document document;
document.edit("Insert text", [](turjan::Edit& edit) { edit.insert({1, 0}, "Hello"); });
```

[API](API.md), [architecture](docs/ARCHITECTURE.md),
[build/package instructions](docs/DEVELOPMENT.md) and
[module/per-source map](docs/MODULES.md) describe the actual boundaries.
The [shared roadmap](../FLTK/typelior/docs/ROADMAP.md#shared-progress-at-a-glance) retains progress/checkpoints.
Only Windows/MSVC has been qualified; no Word parity or long-document latency
target is declared achieved. The 0.3 C++ API/ABI remains experimental.

Extracted from fltk-writer's tested baseline
[fd40cc7](https://github.com/hdijkema/fltk-writer/commit/fd40cc7adc310e42e8829e568985f06e34f20eb3).
Legacy source consumers can temporarily use forwarding headers/targets supplied
by fltk-writer. The engine itself uses `turjan/...` and `turjan::...` only.
Rebuild binary consumers against SDK 0.3. Persistence belongs to the host; Typelior
uses a new versioned payload for selected-character spans while retaining old reads.

New maintained sources grant **LGPL-3.0-or-later**. The original repository
LGPL-2.1 LICENSE is retained; [license inventory](LICENSES/README.md) records the
per-file grants and full dependency notices. Fonts are supplied by the host.

Basic editable rectangular tables are implemented: story-local cell text,
row-major navigation, atomic insert/remove/undo, equal columns and whole-row
pagination with shared screen/PDF geometry. Rich table selection, merged/split rows,
custom widths and inline/floating image layout/input remain later work.
See [the exact layout profile](docs/LAYOUT.md#equal-column-table-profile).

Nested tables are supported at collapsed cell carets, with recursive measurement,
deepest-cell hits and exact parent-caret undo. The bounded profile permits up to
16 table levels and keeps whole outer rows together; merged/custom-width cells,
split rows and rich table-wide selections remain open.

SDK 0.2 adds selected-character font spans and view-local typing attributes over the
same UTF-8 document/history. Body/cell layout resolves actual per-run faces/sizes.
Rebuild static consumers; see [API](API.md) and
[character module](src/character_format.cpp.design.md). Typelior owns feature tests
and its versioned persistence codec; core still has no GUI or database dependency.

Managed paragraph styles now use SDK 0.3: optional-property base inheritance,
validated stable definitions, linked resolved paragraph caches and next-style on
Enter. Updates/history/explicit boundaries remain canonical; GUI/storage stay in
Typelior. See [API](API.md) and the
[decision](../FLTK/fltk-writer/docs/adr/043-managed-paragraph-styles.md) for exact inheritance/compatibility limits.

SDK 0.3.1 adds same-document explicit font-resource replacement and immutable
variable-font coordinates shared by shaping and RGB/PDF. OS discovery remains a
host concern; [API](API.md#exact-font-resource-updates-sdk-031) and
[fonts](docs/FONTS.md) describe ownership, errors and bounded Windows evidence.

SDK 0.4 adds initial character appearance, script geometry and common RGB/PDF
decoration/color/highlight, plus clear and styled Unicode simple case commands.
Rebuild static clients for appended public structures. See
[appearance architecture and limits](docs/CHARACTER-APPEARANCE.md).

## Font effects, SDK 0.5

See [character appearance](docs/CHARACTER-APPEARANCE.md)
for the complete property/command/layout/render chain, display caps, hidden policy,
underline patterns/color, output qualification and explicit limitations. Public
structures require rebuilt consumers; no GUI/database dependency enters core.

## Book character typography, SDK 0.6

Tracking, horizontal scale, manual baseline position and kerning policy/threshold now participate in canonical styles, mixed selection, typing/history and common wrap/caret/ink/PDF geometry. Defaults preserve prior rendering; rebuild static consumers. See [properties, flow, limits and qualification](docs/BOOK-TYPOGRAPHY.md). Typelior conditionally stores these additions in v7 payloads; SQLite remains a host concern.

## Current paragraph and architecture increment

See [current responsibilities and contracts](docs/PARAGRAPH-FORMATTING.md) for SDK 0.7 line spacing, private host dialog composition, optional native numeric controls, recovery compatibility and explicit remaining architecture/performance work.

SDK 0.8.1 adds indexed and current-cell row/column deletion with nested ownership
cleanup, corresponding neighbor carets and exact Undo/Redo. Remaining cells retain
their identities. Last-band deletion removes that table only. It adds no canonical
value or storage fields; GUI/recovery remain host responsibilities. See
[API](API.md#table-band-deletion-sdk-081-2026-12-03).

## Preferred table widths (2026-12-04)

SDK 0.9.0 adds authored preferred column widths and recursive structural minima,
shared by layout/hit/raster/PDF. Static consumers rebuild for the appended Table
member. See [model, commands, geometry and limits](docs/TABLE-WIDTHS.md).

## Current table interaction increment

Tracked cell/row/column/table selections, plain TSV copying, selected-content clearing
and selected-band operations now share canonical history. First properties cover
physical widths/distribution, in-flow alignment/indent and title/description.
The engine is SDK 0.11; fltk-writer is 0.1.4. Rebuild static consumers.
See [contracts, progress and remaining scope](docs/TABLE-SELECTION.md). Merge/split and spanning coverage are delivered in B.1. Table split/join, Row/Cell
properties, headers, borders/shading, floating wrap and captions remain open.

## Cell spans, merge and split (SDK 0.11)

Canonical unique cell owners now carry explicit coverage when merged. Atomic merge,
split/refinement, band edits, tracked selections and common layout/ink/PDF use the
same topology. Rebuild static consumers for changed public layouts. See
[ownership, API, algorithms, persistence and limits](docs/TABLE-SPANS.md).

SDK 0.11.1 adds table split/join and shared eligibility queries. See [table topology](docs/TABLE-SPANS.md) for separator, compatibility, stable ownership and history contracts.

## SDK 0.12: vertical cell alignment

See [cell metadata, edit/editor API, layout and limits](API.md). Rebuild all static clients for the changed Story layout. Engine state/layout remain independent of FLTK and host persistence.

## SDK 0.13: row height and visible geometry

See [row values, edit/editor scope, clipping and limits](API.md). Rebuild all static consumers for Table/LineBox/LayoutCell layouts. Row state, history and geometry remain canonical; no FLTK or SQLite dependency is added.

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

SDK 0.20.1 adds `Edit::replace_document` and `DocxOptions::first_id` so a host can open a file into its live document as one undoable edit; see [the contract](docs/DOCX-PROFILE.md#opening-into-a-live-document).


SDK 0.20.2 reports `Change::document_replaced` through replacement, Undo/Redo and
grouped history. The host can invalidate file associations without interpreting
labels. DOCX preserves narrow/equal saved grids and rejects unresolved theme-color
fallbacks strictly. Rebuild consumers for the new Change declaration; authored
state and checkpoint versions are unchanged. See the shared roadmap and host
QUALITY evidence for the qualified increment.

## Modern table-width increment (SDK 0.20.3)

Native layout and DOCX export share the containing-text percentage basis, without
subtracting table indentation or adding cell padding. Export selects mode 15;
legacy percentage import is an explicit unsupported decision. No authored value,
checkpoint, widget API or external dependency changes. Source designs and the
DOCX profile explain ownership; Typelior ROADMAP/QUALITY retain qualification and
remaining outer-border differences.

## DOCX preservation increment (SDK 0.21)

Heading/body outline roles are canonical paragraph/style values with validated
inheritance, DOCX mapping and host recovery. Native rotated auto-height cell text
wraps within its cell width, avoiding an unbounded nested row. Legal fixed negative
margins and omitted-grid rows remain explicit unsupported imports. This is a
public value-layout change: writer 0.2 and all static consumers must rebuild.
See [DOCX profile](docs/DOCX-PROFILE.md) and Typelior's single roadmap/QUALITY for
actual supplied-document scope; no arbitrary Word compatibility is implied.

## Managed note component (SDK 0.31)

Footnotes and endnotes reuse owned UTF-8 paragraph stories, atomic source references,
numbering, shared shaping and retained raster/PDF geometry. Endnotes append in
reference order; footnotes reserve page-bottom/beneath-text space and continue
original paragraphs across pages. Source editing/Undo and independent FLTK views
share that authority. See [API](API.md), [modules](docs/MODULES.md) and the shared
Typelior roadmap/QUALITY for qualified scope. Actual DOCX note parts, authored
marker/separator fidelity and broader page/table profiles remain open.


## Note interchange qualification (2026-12-10)

SDK 0.32 maps managed footnote/endnote paragraph parts, real references, resolved marker appearance and standard automatic rule templates. Canonical note navigation and conditional host recovery v30 reuse existing ownership/history. Rebuild static consumers with writer 0.14. Custom note profiles remain explicit limits; the local original target still needs header/images. See API, DOCX-PROFILE and host QUALITY for actual qualification.


SDK 0.33 adds an independently editable default repeating header and owned inline
PNG/JPEG images. `Edit::ensure_header(distance)` returns its story;
`Edit::insert_image(position, geometry, width, height, rgba, title, description)`
inserts one canonical selection/deletion atom. Normal text formatting, history and
shared immutable snapshots apply. Optional DOCX resolves real header/media parts;
all admitted picture pixels export as lossless PNG. Layout/raster/PDF share retained
image/header geometry. Center/right tab stops preserve header-style policy. See
[the module architecture](docs/MODULES.md) and adjacent public-header designs for
contracts and unsupported variants; this is a bounded compatibility profile.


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


## Immediate input (SDK 0.41)

The canonical model retains UTF-8 paragraphs, stable IDs and atomic undoable edits.
Unchanged registries/page payloads share ordinary C++ vector storage; mutable values
detach. A fixed private text command validates its complete local write set while
general callbacks retain whole-graph validation. Ordinary one-column paragraph/table
flow can resume the established paginator at block checkpoints and reuse its exact
suffix after physical convergence. Rich dependencies and bounded-work exhaustion
retain cancelled/coalesced full worker layout. The widget repairs changed physical
pixel strips; the engine owns no GUI or OS input.

See [API](API.md), [module flow](docs/MODULES.md),
[checkpoint design](src/layout_flow.h.design.md) and host
[qualification](../FLTK/typelior/docs/QUALITY.md) for measured scope and limits.
A universal sub-10-ms latency guarantee is not implied by these APIs.


ParagraphRegistry shares standard 256-reference blocks between canonical
revisions. Ordinary typing copies only the root block references and the affected
block, retaining unchanged immutable paragraph objects (UTF-8, spans and styles).
Its iterators are random access, not contiguous. Structural insertion/erasure
remains linear. SharedVector separately shares metadata and derived page/line
payloads; no persisted data format changes. The current latency qualification targets the supplied
ordinary one-column body/table profile; fields, notes, lists and complex section
flow continue through the established worker path.

SDK 0.42 adds optional margin-relative real body-table placement and an atomic identity-preserving move operation. The initial renderer profile supports fitting single-page tables with square text wrap; unsupported footnote/column/section/overlap profiles reject explicitly. DOCX uses real numeric tblpPr. Rebuild static consumers with matching headers; see docs/MODULES.md and writer ADR 119 for source/UI boundaries.
