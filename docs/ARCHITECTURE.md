# Engine, widget and application boundaries

```mermaid
flowchart LR
    A[Typelior: commands / chrome / recovery] --> W[fltk-writer: native editor widgets]
    A --> C[Turjan core: state / edits / history]
    W --> C
    C --> S[Immutable snapshot]
    S --> L[Turjan shaping / layout / session]
    L --> R[Turjan RGB / PDF renderer]
    W --> L
    W --> R
```

The engine is the sole canonical authority for authored text, topology, styles,
stable identities, field definitions and command history. The widget translates
native input into commands and layout into screen coordinates; it owns transient
focus/scroll/zoom/selection. Typelior supplies application menus/presentation and
storage. Scheme/AI can use the same headless command API without either GUI layer.

Layout workers retain immutable snapshots/fonts. They coalesce work, cancel
obsolete jobs and publish only current-revision output. Storage workers belong to
the host and retain one complete checkpoint. Neither writes the live Document or
calls a GUI. The owner thread alone edits and manages transient ranges/observers.

Core, shaping, layout and renderer are separate exported targets. Optional discovery
is request-driven, including when core is consumed from a fully featured SDK. Native
FLTK dependencies are exclusively in fltk-writer, which can build against an
installed engine. Typelior can consume source checkouts or installed packages.

The extraction starts from a committed working baseline. Implementation and source
designs moved together. fltk-writer retains temporary source compatibility forwards
and a shared roadmap; it contains no second copy of the engine implementation.
Existing binaries require rebuilding because namespace/symbols change. Serialized
host checkpoints retain the same explicit fields/version/bytes.

Current scope/limits are in [API.md](../API.md) and [LAYOUT.md](LAYOUT.md). The
original [source-backed decisions](../../FLTK/fltk-writer/docs/adr/README.md) and
[research](../../FLTK/fltk-writer/docs/research/engine-audit.md) remain available in
the shared project history. The [extraction decision](../../FLTK/fltk-writer/docs/adr/033-independent-engine.md)
records repository/compatibility/qualification details.

## Initial table editing and flow

The canonical Table and its owned cell stories remain the only authority. TextEditor
resolves one story for ordinary text commands; insertion composes a body paragraph
split and canonical table creation in one edit. Layout reuses paragraph_lines inside
equal-width cells, measures complete rows and returns cells alongside glyph geometry.
PageRenderer clips cell text and strokes that geometry in RGB/PDF; no GUI model is
added. Typelior supplies dimensions/dialogs and persists the existing v1 topology.
See [layout profile](LAYOUT.md) and [ADR-035](../../FLTK/fltk-writer/docs/adr/035-editable-tables.md).

## Image resource foundation

An anchored image may own shared immutable ImageData (decoded RGBA8). Edit::add_image
copies caller bytes before publication. Snapshot/history sharing retains resources
without per-keystroke pixel copies; object/ownership deletion drops only current
references. Checkpoint import deep-copies across the external ownership boundary.
Pixel dimensions and FrameGeometry twips remain distinct. Host decoding, layout/
paint, clipboard and compressed-file preservation are separate upcoming work.
See [ADR-036](../../FLTK/fltk-writer/docs/adr/036-owned-image-resources.md).

## Nested flow

TextEditor inserts into its selected body/cell story and retains original live
caret identity. table_rows recursively measures local-y cell/line geometry within
parent content width, then outer body flow places whole rows onto pages. The same
LayoutCell ownership supports deepest-cell hits and unchanged Cairo clipping/grid.
Native painting/history/storage consume canonical values without another table
model. Depth is bounded to 16 table levels in editing/layout; canonical topology
itself remains more general. [ADR-038](../../FLTK/fltk-writer/docs/adr/038-nested-cell-tables.md).

## Selected characters and typed text (2026-11-30)

Paragraphs retain one canonical UTF-8 text plus sparse full resolved font overrides.
The format module maps those intervals during text edits and supplies effective
queries; it introduces no private editor buffer. TextEditor owns local selection
and pending typing attributes. Selected-range formatting publishes one Document
edit; caret formatting waits for actual insertion. Paragraph presets are host
policy and may clear direct spans alongside new defaults in one transaction.

Layout itemizes a grapheme using its effective first-scalar style and merges only
matching direction/script/font/size runs. Existing glyph geometry and renderer are
reused unchanged. The worker reads retained snapshots; GUI/storage stay outside
core. The sparse resolved model deliberately precedes linked stylesheet/inheritance
and advanced character decoration. It does not claim complete complex-script style-
boundary behavior or Word equivalence. The native SDK ABI change is explicit in
0.2; compatible persisted reading is a separate host codec responsibility.

Managed paragraph styles now use SDK 0.3: optional-property base inheritance,
validated stable definitions, linked resolved paragraph caches and next-style on
Enter. Updates/history/explicit boundaries remain canonical; GUI/storage stay in
Typelior. See [API](../API.md) and the
[decision](../../FLTK/fltk-writer/docs/adr/043-managed-paragraph-styles.md) for exact inheritance/compatibility limits.

## Font resource replacement

Authored revisions and font-resource generations are separate identities. The
owner-thread host can replace explicit immutable bindings without editing text or
replacing views/history. Each worker job retains both its snapshot and resources;
publication requires current snapshot and generation. OS discovery remains a host
adapter. FontFace retains variable coordinates so shaping and raster/PDF cannot
accidentally select different design instances. See [font contract](FONTS.md).

## Missing style fallback, SDK 0.3.2

FontFace now retains optional FontSynthesis bold/italic flags alongside bytes,
index and axes. The host prefers real matching faces and enables only missing
effects. HarfBuzz receives explicit embolden/slant; render.cpp shares bold ink and
the italic font matrix between bounds/RGB/PDF. This extends resource inputs only,
without toolkit/OS/persistence dependencies. See
[ADR-046](../../FLTK/fltk-writer/docs/adr/046-missing-font-style-synthesis.md) and
[API](../API.md#missing-face-synthesis-sdk-032) for behavior and qualification.

## Character appearance, SDK 0.4

Independent authored properties flow through immutable spans/patches and inherited
definitions into retained run paint/script geometry. Exact font decoration metrics,
shared RGB/PDF and complete ink bounds remain toolkit-independent. Clear/case reuse
canonical history. See [flow and limits](CHARACTER-APPEARANCE.md).

## Current paragraph and architecture increment

See [current responsibilities and contracts](PARAGRAPH-FORMATTING.md) for SDK 0.7 line spacing, private host dialog composition, optional native numeric controls, recovery compatibility and explicit remaining architecture/performance work.

## Table ownership deletion

SDK 0.8.1 shares one private ownership-closure operation between whole-table/object
removal and row/column deletion. Cell membership detaches before owned content is
removed. Each root maps its tracked endpoints to its corresponding surviving
neighbor. Only the complete transaction is validated/published; Undo retains
immutable resources and original registrations. No UI/storage layer enters core.
See the [public contract](../API.md#table-band-deletion-sdk-081-2026-12-03).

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

## Cell spans, merge and split (SDK 0.11)

Canonical unique cell owners now carry explicit coverage when merged. Atomic merge,
split/refinement, band edits, tracked selections and common layout/ink/PDF use the
same topology. Rebuild static consumers for changed public layouts. See
[ownership, API, algorithms, persistence and limits](TABLE-SPANS.md).

## Table split/join boundary

The existing table_edit.cpp owns parent-block neighbor resolution, conservative
compatibility queries, owner reparenting, span rebasing and separator mutation maps.
It reuses immutable history; no new model, serialization field or GUI dependency.
TextEditor resolves tracked structural endpoints against current story owners.
See [B.2 contract](TABLE-SPANS.md).

## SDK 0.12: vertical cell alignment

See [cell metadata, edit/editor API, layout and limits](../API.md). Rebuild all static clients for the changed Story layout. Engine state/layout remain independent of FLTK and host persistence.

## SDK 0.13: row height and visible geometry

See [row values, edit/editor scope, clipping and limits](../API.md). Rebuild all static consumers for Table/LineBox/LayoutCell layouts. Row state, history and geometry remain canonical; no FLTK or SQLite dependency is added.


## Immediate input and checkpoint flow (SDK 0.41)

```mermaid
flowchart LR
  E[TextEditor UTF-8 input] --> D[Controlled atomic text command]
  D --> S[Immutable snapshot and shared registries]
  S --> P[Fresh changed-paragraph shaping]
  P -->|same flow| L[Complete current geometry]
  P -->|changed flow| R[Resume established paginator]
  R -->|page and y converge| L
  R -->|unsupported or work limit| W[Coalesced worker]
  W --> L
  L --> V[Writer owner-thread refresh]
  V --> T[Repair changed physical tile strips]
```

Only the fixed private inline command may bypass general whole-graph validation.
It cannot change topology or insert object/paragraph atoms. Existing immutable
registry maps remain valid throughout that private draft. Foreign checkpoints
still detach caller-owned values and undergo complete admission validation.
The core remains independent of FLTK, application storage and screen resources.
Cold layout stays available for independent source/glyph/caret/page comparison.


## Paragraph reference blocks (SDK 0.41)

Canonical revisions now share ParagraphRegistry blocks of 256 immutable paragraph
references. Inline writes detach one block; structural insertion/erasure remains
linear. Const iteration/indexing preserves source order, identities and ownership.
The registry is random access, not contiguous. Foreign admission still isolates
pre-existing mutable aliases. The adjacent paragraph_registry.h design documents
these public borrow/failure contracts. Checkpoint v38 and DOCX fields are unchanged.


```mermaid
flowchart LR
  K[Owned text event] --> E[TextEditor]
  E --> D[Fixed inline command]
  D --> C[Shared root and changed paragraph block]
  C --> V[Local validation and canonical revision]
  V --> L[Existing paginator checkpoints]
  L --> P[Shared unchanged pages and line payloads]
  P --> W[Writer repairs visible physical strips]
  V --> R[Queued immutable recovery snapshot]
  R --> B[Host persistence worker]
```

[ParagraphRegistry](../include/turjan/paragraph_registry.h.design.md) owns reference
blocks; [SharedVector](../include/turjan/shared_vector.h.design.md) owns shared
metadata and derived payloads. Neither introduces a second source authority.
General structural commands retain graph validation and worker layout; measured
latency scope and open fallback work remain in the shared ROADMAP/QUALITY.
