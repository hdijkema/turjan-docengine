# Snapshot topology lookup and validation

Lookup functions scan snapshot-owned vectors and story blocks. There is no shared
mutable lookup cache. validate_structure builds temporary indexed registries,
validates all IDs across paragraphs/stories/tables/objects/bookmarks/fields, and
requires one body and exactly one direct owning block for each paragraph/table.

Tables validate multiplication/count and unique row-major cell ownership. Notes and
first frames validate child-story kind/owner. Ownership walks must reach the body;
frame walks must be connected and acyclic and stay in one text-box story. Every
frame attachment is checked against its story/descendants. Local visited sets bound
invalid walks. Missing references are translated from out_of_range into structural
invalid_argument; ordinary lookup keeps the distinct missing-ID contract.

Bookmark endpoints must be valid UTF-8 boundaries with valid affinity and belong
to the same story. Object bookmarks must remain collapsed with equal endpoint
affinity. Fields validate their attachment; dangling REF target IDs remain allowed
because deleting a bookmark must yield missing_target rather than name rebinding.

Document::edit invokes validation before publication/history. Allocation failure or
invalid topology therefore cannot publish partially authored structure. Immutable
snapshots can be validated concurrently without Document or FLTK. Initial lookups
and state-vector copies remain linear; no large-document performance claim follows.
Typelior tests invalid ownership, duplicate blocks, cycles, history and readers.

## Pixel bounds and ownership validation

check_image performs 64-bit dimension multiplication and enforces the 8192-per-axis,
16M-pixel and exact RGBA byte-count limits before ImageData copies caller input.
validate_structure calls the same check for imported image resources and rejects
pixels on a non-image owner. This also detects a malformed moved-from ImageData
passed through an externally assembled checkpoint. Legacy null-resource images
remain structurally valid; layout still rejects unsupported object flow explicitly.
Typelior's images.cpp checks copied bytes, alpha, history, import and invalid input.

## Managed styles, SDK 0.3

The global identity index includes NamedStyle IDs, rejecting collisions with paragraphs/stories/tables/objects/bookmarks/fields. Definition reference/cache validation is performed by document.cpp through the style module.

## Preferred table widths (2026-12-04)

validate_table_widths rejects a nonmatching vector, widths <=216 and a total
outside signed Twips. The document structure validator invokes it for every table,
so checkpoint imports cannot bypass authored width constraints. The free validator
also allows Edit to check a private candidate before assignment.

## Structural tables, SDK 0.10 (2026-12-04)

Canonical table validation now checks TableProperties alignment, nonnegative twip indent and bounded valid UTF-8 title/description. Titles reject LF; descriptions permit LF; NUL/CR reject through the Unicode boundary. All imports and committed mutations share this validation.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

check_cell_grid bounds dimensions/cardinality without allocating or scanning
ownership. table_cell_at maps one logical coordinate; table_cell_address searches
one current owner and returns its coordinates or nullopt. These replace repeated
index formulas at actual engine call sites. Full structure validation remains
the authority for unique story ownership. Both queries leave snapshots/history
unchanged; no span support or geometry cache is introduced.

## Spanning cells, SDK 0.11 (2026-12-04)

Explicit extents are validated for unique ownership, sorted anchors, bounded positive dimensions and full non-overlapping coverage. Queries resolve implicit or explicit cells; table_rectangle iterates closure over intersected extents. Full graph validation still checks paragraph/story/object ownership.

## Vertical cell alignment (2026-12-04)

Full graph validation rejects invalid cell alignment enumerations and non-top values on non-cell stories, including imported checkpoints. Stable ownership remains the authority; no parallel per-grid property map is introduced.

## Row heights (2026-12-04)

Full graph/import validation checks the optional complete row set. Automatic requires zero; minimum/exact require positive twips. Total bounds reject overflow. The default query is pure and indexed by logical rows, separately from spanning owners.

## Table sections 1.2/1.3: sizing and cell geometry

Validate custom margins only on cells and bounded percent widths. Width shape validation accepts positive logical units; full graph validation checks explicit physical spanned cell widths against their actual margins. Percent weights are validated through resolved layout constraints.


## Table appearance extension

Shared logical-grid border overrides and cell-owned shading are validated and remapped through structural edits. Completed layout resolves presets and visible segments; Cairo consumes that same geometry for screen/PDF. See docs/TABLE-APPEARANCE.md for bounds, inheritance, merge/split and verification contracts.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

## Repeated header increment (2026-12-05)

Full graph validation includes the header prefix boundary independently of appearance flags.

See engine docs/TABLE-HEADERS.md and Typelior [table chapter](../../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) for contracts, qualification and open flow limits.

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

## Hyperlink source validation (2026-12-09)

Every published/recovered paragraph validates its hyperlink spans before its identity enters the topology indexes. This rejects malformed offsets, UTF-8 splits, overlaps, redundant neighbors and invalid target/tooltip data; source remains private on failure.


## Single-level lists (2026-12-09)

Global identity checks include ListDefinition. Private numbering validation rejects bad patterns, duplicate/reserved IDs and missing paragraph references before a graph is admitted.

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

Validation requires one note owner per slot, matching U+FFFC bytes, an exclusive
after-affinity anchor and a body/cell location. Existing ownership/cycle rules still
apply. editing_boundaries splits managed slots from adjacent Unicode segments and
reuses the unchanged core grapheme algorithm on each plain segment. Literal U+FFFC
has no special object status. Returned offsets are source bytes, not visible numbers.

Boundary lookup collects managed anchor IDs once, then scans paragraph bookmarks;
plain/no-note documents retain the direct Unicode fast path. No persistent mutable
index or cross-thread cache is introduced.

## Note policy/appearance increment (2026-12-09)

validate calls validate_note_settings before paragraph/ownership traversal. Invalid
enums, zero/out-of-range starts and invalid placement reject every state admission,
including direct checkpoints; no note policy bypass is introduced.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

Validation permits optional NoteMarker only on managed inline notes and validates its complete CharacterStyle through the existing style contract. Ownership, source atoms, IDs and deletion rules remain unchanged.

Marker-only font names also pass the existing canonical UTF-8/NUL/CR validator. Invalid names reject both atomic marker edits and untrusted recovered structure; the published snapshot stays unchanged.


## Default headers and inline pictures (SDK 0.33)

Validation admits only the bound header root, validates its distance and ancestry, and checks image metadata/atom ownership. Managed image atoms must have decoded pixels, exclusive collapsed after-affinity anchors and canonical placement. Orphan headers and note markers attached to images reject.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Validate unique inline atom ownership across fields and note/image/math objects, field UTF-8/date metadata, bounded mathematical trees, custom property strings and independent header bindings. editing_boundaries isolates every managed source atom from adjacent combining marks. Text-frame child stories remain part of the ordinary acyclic owning graph.


## Book compatibility increment (Windows profile qualified)

Validates independent root-owned footer stories and every section/footer binding, physical section setup and frame appearance. Missing/wrong story types, invalid insets/rotation/background/outline reject before publication.


## Structured-report compatibility (implementation in qualification)

Validate every independent header/footer story and section binding, local control ownership, contents range/identity and inline bookmark-page source slots. Existing shared graph/UTF-8 validators remain the only publication gate.


## Scientific document increment (SDK 0.38)

External image strings are bounded UTF-8 inert metadata on image objects only, exclusive with pixels. A managed inline image may own either pixels or a link; other objects cannot carry that payload. Existing bookmark, source-slot and geometry validation still applies.


## Authored font alternatives (scientific profile)

Font alternatives are limited to 1024 pairs, each nonempty UTF-8 family name at most 256 bytes without controls, with acyclic chains of at most 64 aliases. The same import boundary protects the host's fallback resolver from malformed recovery or DOCX metadata.


## Margin-relative sidebar increment

Coordinate-origin validation rejects simultaneous page/margin flags and forbids margin/reflection flags on non-text-frame objects. Existing positive extent, inset, wrap and border invariants still apply before history publication.


## Large-document increment (SDK 0.40)

Published find_paragraph/story/table/object and paragraph_story use the exact owner-checked immutable registry index. Unknown IDs retain out_of_range. Unpublished copies/candidates use historical linear lookup, preventing stale position/membership after direct graph editing.

## Floating placement validation
Validate all position/distance values as nonnegative bounded twips, and require the table's canonical parent to be the body. Page-fit/layout-profile validation stays in the paginator, where natural row heights and fonts are available.
