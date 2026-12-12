# DOCX interchange profile

DOCX is an optional headless component (`turjan::docx`), separate from layout,
rendering and the FLTK adapter. It reads/writes actual OPC ZIP packages, not
checkpoints renamed to `.docx`. This is a first interchange profile, not a claim
of arbitrary Word fidelity. Qualification results belong in Typelior's tests.

```mermaid
flowchart LR
  Host[Typelior: paths and save policy] --> API[import_docx / export_docx]
  API --> Package[miniz: bounded memory ZIP]
  Package --> XML[pugixml: namespace-aware conversion]
  XML --> Model[Validated canonical checkpoint / immutable snapshot]
```

## Public contract

Enable `TURJAN_BUILD_DOCX=ON`. Installed consumers use
`find_package(turjan-docengine 0.38 CONFIG REQUIRED COMPONENTS docx)` and link
`turjan::docx`. Include `<turjan/docx.h>`. Only core's utf8proc/Threads
dependencies are required; GUI, Cairo and font discovery are unnecessary.

`import_docx(bytes)` returns an independent validated checkpoint and coverage
report. Construct `Document(result.checkpoint)` to edit it. IDs are newly
allocated, not Word IDs. `export_docx(snapshot)` returns owned bytes/report;
the host chooses a destination and performs any atomic replacement. Neither
operation changes a live document, writes files or accesses external resources.
Calls use private state and may run on a worker with an immutable snapshot.
An optional stop token throws `DocxCancelled`; an unsupported functional feature
throws `DocxUnsupported` with its report. Malformed/resource-limit failures throw
`invalid_argument`. Explicit `DocxOptions{true}` permits reported omissions;
it must never become an application's silent default save policy.

## Structured report increment (SDK 0.36)

Section-local default/first/even headers remain independent editable stories;
continuous boundaries support common paper/horizontal extent with different vertical
margins. Header frames/images/typed page fields reuse the existing page-part model.
Text/date/dropdown SDTs become self-contained local controls. Their visible caches,
type, alias/tag, metadata ID and choices are retained. External dataBinding is
explicitly detached with an information report, not silently advertised as active
SharePoint/document-management synchronization. A control-wrapped tc is a real
owned cell; truly sparse table grids still fail.

A spanning TOC remains a standard complex field with editable cached paragraphs,
hyperlinks and nested semantic PAGEREF fields. Bookmark ends immediately following
a body paragraph are supported. Actual reference page values stabilize through the
shared layout; cached source results stay intact. Decimal PAGEREF plus hyperlink/
MERGEFORMAT switches are supported; relative or custom-format switches remain
unsupported. The SDK does not yet regenerate
the entire heading list. Standalone scalar display can wrap in narrow cells while
retaining its atomic source slot. Number/tab geometry follows authored suffix stops,
and adjacent hard/page-before constraints do not invent a blank page.

Supported conditional table font/fill/margins/edges resolve to direct appearance;
source style links/cnfStyle caches normalize explicitly. This is not live table-
style editing. Applied unsupported conditional properties remain coverage issues.
ASCII-only source can normalize unused complex-script face overrides; actual
non-ASCII differing script faces remain unsupported. All limits and normalization
reports remain distinct from exact Word layout equivalence.

## Book compatibility increment (SDK 0.35)

Admits same-geometry books with next-page section boundaries, editable default/first/even footer parts,
first-page policy, decimal page restarts, facing-page mirrored margins and inline
hard page breaks. Explicitly empty footer parts remain distinct from inherited
bindings. Word's page-number building-block wrapper is reported as an informational
normalization while its ordinary paragraphs and typed page fields remain editable.

Rectangular legacy VML text boxes are normalized to owned modern DrawingML text
stories, including insets, wide square wrap, fill and a solid outline. Paragraph-
relative nonwrapping PNG/JPEG pictures retain a center rotation. Neutral noFill
picture properties are admitted. Unbreakable inline images contribute structural
cell-width minima; their pixels are never shrunk to hide an overflow.

Continuous/odd/even section starts, mixed page sizes/margins, general section-local header variants, narrow side wrap,
frame chaining, arbitrary VML/effects and exact Word raster equivalence remain
outside this package. See the shared ROADMAP/QUALITY for actual qualification.

## Current compatibility increment (SDK 0.34)

The initial/dated sections below describe their original deliveries. Current
admission additionally includes hyperlinks, note parts/markers, inline PNG/JPEG,
default/first-page headers, page-relative header-owned nonwrapping text frames,
style-bound decimal hierarchy levels 0..8, explicit list-marker appearance and
unconditional custom table run/margin/border defaults. Soft hyphens remain source
characters with conditional visible hyphens at actual line breaks.

Managed fields preserve PAGE/NUMPAGES, custom string DOCPROPERTY values and static
date-picker metadata/cache. Header fields are evaluated for each final physical
page, independently of authored text and Undo. The first header's larger paragraph
reservation affects only that first page. Text frames remain owned editable stories.

OMML preserves bounded sequences/text, square radicals, default round delimiters
and functions as semantic nodes. Native layout paints generated mathematical glyphs
and overbar rules for one source atom; DOCX reconstructs real OMML. There is no full
equation-editing dialog or general MATH assembly engine in this package.

Limits remain explicit: conditional table styles, arbitrary numbering formats and
numbering-style indirection, even-page headers/multiple sections, flowing body page
fields, other field instructions/custom-property types, nonrectangular/filled/
rotated/wrapping/autofit/multicolumn frames, tables inside page frames and general
OMML need separate support. Review comments/tracked changes and general floats
remain broader roadmap work. Exact Word raster/line fidelity is a separate gate.

See the module map, per-source designs and shared ADR 110. Private acceptance data
stays untracked; synthetic OPC, model/recovery/layout and native host tests qualify
the declared combinations.

## Initial mappings

- UTF-8 scalar sequences, paragraph boundaries, tabs and soft LF breaks.
- Paragraph styles, base/next links, resolved run properties, script position,
  underline styles/color, effects, tracking, scaling and kerning thresholds.
- Single page section and margins; paragraph indents, spacing, left tabs,
  widow/orphan, keep-next, keep-lines, page-break-before and outline-level properties.
- Ordinary/nested tables, grid widths, percentage widths, gridSpan/vMerge,
  cell margins, vertical alignment, text direction, shading, borders,
  row heights/splitting, repeated header prefix and accessibility text.
- Bookmarks with endpoints in the same canonical story.

This list describes implemented mappings; tests must establish the supported
combinations. Unsupported source properties are reported, even when a useful
partial conversion is possible. The exclusions in the original profile have been superseded only by the explicit
current/dated increments in this document. Conditional table styling, broader
review/float/field/section behavior still requires separate admission. Rendering imported content and matching Word pagination are
separate qualification tasks.

Three normalizations keep the visible result and are therefore **information**, not
omissions: autofit tables keep their saved `tblGrid` widths (later content-based
resizing is not re-evaluated); theme-relative colors (ink, borders, shading) use the
explicit RGB the file carries (automatic/missing RGB remains unsupported); and character styles are flattened into direct run
formatting along their `basedOn` chain (the link to the style is lost). A document
with only such notices imports under the strict default.

## Opening into a live document

A host opens a file as one undoable edit instead of creating a new `Document`, so
all views, layout sessions, recovery and Undo keep working:

```cpp
auto frontier = document.checkpoint().next_id;
auto result = turjan::import_docx(bytes, {.first_id = frontier});
document.edit("Open DOCX", [&](turjan::Edit& edit) { edit.replace_document(result.checkpoint); });
```

`first_id` allocates every imported identity from the frontier (and does not give the
first body paragraph the fixed ID 1), so no ID of the current document or any
history state is reused. `Edit::replace_document` validates the graph like
`Document(checkpoint)`, rejects identities below the frontier, then replaces the
whole draft. Tracked selections collapse to the start of the new body; Undo restores
the previous document and selections exactly, and Redo restores the import. A
failure at any step leaves the document and its history unchanged. Callers should
capture the revision when importing and use the revision-checked `edit` overload if
the document may change while a dialog is open. Import and export are synchronous
and bounded; a host that needs a responsive window runs them on a worker with a
stop token and an immutable snapshot.

## Normalization and limits

Word uses half-points for font size/baseline/kerning, eighth-points for borders,
and fiftieths of a percent for relative table width. Values outside exact mappings
are reported. Word style toggles become absolute engine overrides against the
current base; future base edits need not reproduce Word's toggle algebra.
Style keys/IDs and package part ordering are not preserved as original bytes.
Unused style definitions and proofing/derived metadata are not document content.
Word requires a final paragraph after a nested table in a cell: export adds a
minimal empty tail with an informational notice if necessary. This does not
change the source; a later import can contain that structural paragraph.

The bounded profile accepts at most 64 MiB archive/expanded parts, 4096 parts,
128 XML levels, two million XML nodes, 16 nested tables and bounded canonical
properties. Encryption, macros, duplicate/ambiguous names, unsafe package paths,
external core relationships and DTDs reject. XML conversion is not full ECMA
schema validation. Unknown content is never fetched over a network.

## Maintained implementation

- [Public contract](../include/turjan/docx.h.design.md).
- [Package/namespace layer](../src/docx_package.cpp.design.md).
- [Formatting mappings](../src/docx_properties.cpp.design.md).
- [Document/story/style conversion](../src/docx_document.cpp.design.md).
- [Table conversion](../src/docx_tables.cpp.design.md).
- [Private state](../src/docx_internal.h.design.md).
- [Dependency provenance](../third_party/README.md).

Typelior owns synthetic roundtrip tests, deterministic damaged-XML mutation tests,
external pinned-fixture qualification and optional isolated Word captures. No
patient/recovery/user documents are test inputs. A successful roundtrip of supported
cases does not establish full DOCX compatibility or production readiness. See
Typelior's QUALITY.md and writer ADR 093 for the recorded evidence and limits.

## Replacement notification and file safety (SDK 0.20.2)

Change::document_replaced identifies successful whole-document replacement and
Undo/Redo across that boundary, including grouped history. The engine supplies
only this generic metadata. Typelior clears the file association and requires
Save As after replacement history navigation; a successful Open associates its
chosen path after publication. Ordinary Undo/Redo does not clear the path.
No authored model or checkpoint extension is needed; rebuild consumers for the
updated Change declaration. Theme normalization applies only to actual explicit
RGB, and saved narrow/equal autofit grids remain physical preferences.

## Modern table measurement (SDK 0.20.3)

Exports contain an explicit settings relationship/part selecting compatibility
mode 15. Relative widths use the complete containing text extent; indentation
changes placement and cell margins remain internal. This aligns the large-scale
basis with modern Word, including nested cell parents. Word's remaining outer-
border width/origin corrections are a recorded limitation, not exact parity.

Import reads the compatibility mode only. A relative table in legacy mode 12/14,
without an explicit mode (default 12), or in an unknown mode reports
`table-percent-compatibility` as unsupported. Strict import refuses; approved
partial import keeps the warning and uses modern measurement. Existing saved
grids do not establish preservation of that legacy dynamic width. Other settings,
legacy table alignment and full historical layout emulation remain open.

Reference: [Microsoft compatibilityMode](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-docx/90138c4d-eb18-4edc-aa6c-dfb799cb1d0d)
and [preferred table width](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.wordprocessing.tablewidth).

## Outline and structurally unsupported files (0.21)

Heading levels 0..8 and body 9 survive paragraph/style import/export. Optional
style absence inherits; explicit 9 overrides an inherited heading. Redundant
paragraph defaults are omitted so later base-outline edits retain inheritance.

Negative Word top/bottom margins are legal fixed-margin/header flow, which the
current positive-body PageSetup cannot reproduce. Report fixed-page-margins as
unsupported even under omission approval. Sparse table rows similarly require
omitted-grid ownership not currently represented: sparse-table-row rejects
partial import rather than fabricating cells. These failures are distinct from
malformed spans, invalid outline values and corrupt ZIP/XML.

The host clears the ordinary Save destination after any approved unsupported
omission. Only an explicit Save As can associate a partial document with a file.
Normalizations classified as information keep the ordinary file association.

## SDK 0.22.1 layout qualification

Seven production-export/reimport controls retain rotated row frames, line counts
and baselines; an actual Word 16.0.20625 oracle checks their rotated text column
breaks offline. This improves the existing admitted paragraph/table profile. It
adds no XML feature coverage and does not resolve section/header/field/image,
conditional table style or standalone rotated auto-height gaps. Required minimal
cell-tail insertion remains an explicit export information notice; exact model
roundtrip fixtures represent that Word tail canonically before saving.

SDK 0.22.2 adds a scoped compact rotated auto-row layout correction, with an owned
source-hashed Word short-text control and strict production export/reopen checks.
It adds no XML feature coverage: multiple sections/columns, conditional styles,
fields, images and the other reported omissions remain unsupported. Long/narrow
rotated content retains the bounded noncompact profile instead of accepting an
overflowing Word-like compact row.

## SDK 0.22.3 paragraph sides

Signed physical paragraph left/right indents (including current-profile start/end
aliases) are admitted and re-exported without clipping their values to zero.
Hanging first-line offsets remain separate. This does not admit fixed negative
page margins, negative table placement, contextual spacing, OpenType ligature
policy, hyperlinks, notes, headers/footers, lists or page text columns. Their
existing unsupported diagnostics and explicit omission policy remain active.

## Contextual spacing (SDK 0.23)

w:contextualSpacing now maps direct/named/default paragraph values, including an explicit false overriding inherited true. Resolved properties and strict export/reimport retain authored spacing amounts. The previous contextual-spacing loss is removed. An enabled allowSpaceOfSameStyleInTable compatibility switch is separately reported as contextual-spacing-table-compatibility because reversing cell semantics is not modeled. Other settings, auto-spacing, lists, columns and headers retain their declared gaps. This supersedes only the contextual-spacing exclusion in the older signed-indent note.

## Hyperlink profile (SDK 0.24)

w:hyperlink supports external namespaced relationship IDs, internal w:anchor, tooltip and styled run content. Adjacent equal segments are coalesced canonically. Writer uses main-part external relationships and internal anchors, leaving unrelated packages unchanged. Missing/duplicate/wrong-role/nonexternal relationship data rejects; nested links and navigation frames/docLocation report explicit loss. External targets are never fetched or opened. This does not imply notes, headers or images are mapped.


## Simple numbering (SDK 0.25)

Direct numPr can use level zero decimal patterns and Unicode bullets with a positive
start, left label and tab suffix. Separate num instances retain independent counters;
level-zero startOverride is supported. Level paragraph properties precede direct
pPr. Only used levels matter, so unused hybrid-gallery levels do not force loss.
Symbol F0B7 is normalized to Unicode U+2022 with an information report. Export emits
semantic numbering.xml/relationships/content types, not typed label prefixes.

Higher used levels, style-linked numbering, roman/alphabetic formats, separate label
fonts, full lvlOverride, alternative suffixes and unsupported level properties remain
reported. Missing/duplicate references reject. RTL list layout is outside this first
profile. Ordinary documents without list definitions keep their previous package
bytes. This supersedes the earlier blanket numbering exclusion only within this
scope; endnotes, header pictures, ligatures and other gaps remain independent.

## Optional ligatures (SDK 0.26)

All 16 MS-DOCX w14:ligatures values map to the canonical four-bit policy, including
explicit none and inherited standardContextual. Only the exact Word 2010 extension
namespace is admitted, with its namespaced val attribute. Missing/duplicate values
reject; unknown values, extra properties and wrong namespaces remain explicit
unsupported features. Export declares w14/mc:Ignorable only when needed. Unauthored
legacy packages retain their former bytes.

The legacy shaper default is deliberately distinct from explicit none. DOCX cannot
express a reset to that implementation policy above an explicitly configured named
base: export reports ligature-font-default, including empty paragraphs. The UI
exposes inheritance and the 16 portable choices, not that reset. Font support,
tracking suppression and required shaping features remain separate. This
supersedes the older blanket ligature exclusion, not endnote/header limitations.

## Note settings / Word defaults (SDK 0.29)

Effective footnotePr/endnotePr policy now reads document settings and current single-
section overrides. Supported formats are decimal/lowerRoman/upperRoman; starts are
1..65535. Continuous/section restart is supported; footnote eachPage retains its
layout-dependent policy. Positions map pageBottom/beneathText and sectEnd/docEnd.
Word's omitted endnote format is lowerRoman; this deliberately follows Word rather
than ECMA's decimal default. Footnote sectEnd normalizes to beneathText with an
information report. Zero starts, other formats and endnote eachPage remain explicit
unsupported values; malformed ranges/missing/duplicate values reject.

Export writes only effective nondefault globals before compatibility settings;
ordinary packages keep earlier bytes. Namespace aliases are supported; unknown
properties/attributes report loss. Unused separator-template ID lists remain outside
used-note admission, as before. Actual endnote/footnote references, note bodies,
body-marker styles, custom separators and note pagination still have strict gaps;
settings support does not flatten or silently admit them.

## Managed footnote/endnote parts (SDK 0.32)

Related footnotes/endnotes parts now map normal note IDs to exclusive managed
references and original owned paragraph stories. Arbitrary valid internal paths,
Word prefixes, distinct kind ID spaces, note-local links/bookmarks, styled leading
markers, empty notes and multiple paragraphs are supported. Standard separator and
continuationSeparator templates use existing automatic rule geometry. Marker styles
are resolved canonical NoteMarker values; native defaults materialize on import.
The optional single NBSP in the marker run is an owned gap; all other source text
remains editable. Linked character styles retain the existing information report.

Export emits real note elements/relationships/content types and per-part external
hyperlink relationships, excluding internal ownership bookmarks. Strict two-cycle
qualification checks note text/order, marker appearance, rules and source atoms.
Malformed IDs, missing/duplicate targets/references, wrong markers/selectors and
external core relationships reject; no URL is fetched. Custom rules/marks, missing
own markers and unreferenced normal bodies report unsupported. Note tables and
legacy attachments remain unsupported. Page-dependent policy is distinct from
actual layout admission. Existing header/image and other feature limits remain.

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
