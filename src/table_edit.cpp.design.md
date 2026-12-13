# table_edit.cpp

Own canonical merge/split construction and common new-cell/table-assignment helpers.
new_table_cell creates a story/direct paragraph, inherits style and records the
neighbor fallback for late caret Undo. assign_table sorts unique owners by anchor,
normalizes dense unit extents and validates coverage/widths before assigning the
private draft. Both are private Edit helpers reused by band editing.

merge_table_cells closes a rectangle, gathers complete block sequences, moves them
into its upper-left owner and removes redundant story records. It never rewrites
paragraphs or attachment IDs. split_table_cell refines axes by gcd, expands unrelated
extents, divides preferred widths exactly and creates empty styled owners while
retaining source contents top-left. Publication/rollback/history belong to Document.
See [contracts, limits and data flow](../docs/TABLE-SPANS.md).

## B.2 (2026-12-04)

table_block scans ordered parent blocks; expendable_separator excludes text, references, reserved/sole paragraphs. Queries drive compatibility. Split reassigns owners and rebases normalized extents, inserts a fresh gap using append history. Join concatenates unique owner/extents, removes the lower table and optional gap with a removal map. Both retain all owned content/attachments and reject crossing spans or incompatible neighbors.

Qualification lives in Typelior: table_topology.cpp, SQLite reopening, native shared views and table layout/PDF cases.

## Vertical cell alignment (2026-12-04)

The alignment setter changes only the stable owning Story and marks an actual change. new_table_cell copies neighbor alignment before vector growth, for split/band inheritance. Merge retains the upper-left owner; table split/join move owners without overwriting individual cell formatting.

## Row heights (2026-12-04)

The private row setter normalizes through assign_table, preserving no-op history and implicit defaults. Grid refinement divides authored heights while conserving their sum and rejecting zero nonautomatic subdivisions. Table split slices row records; join concatenates individual records instead of demanding equal per-row properties. Merge preserves row properties.

## Table sections 1.2/1.3: sizing and cell geometry

Inserted/split owners inherit neighbor margins alongside vertical alignment before story-vector growth; merge retains upper-left properties. Margin edits preserve paragraph/content identity.


## Table appearance extension

Shared logical-grid border overrides and cell-owned shading are validated and remapped through structural edits. Completed layout resolves presets and visible segments; Cairo consumes that same geometry for screen/PDF. See docs/TABLE-APPEARANCE.md for bounds, inheritance, merge/split and verification contracts.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

## Repeated header increment (2026-12-05)

Prefix setter, merge/refinement and split/join preserve validated header membership. Independent lower headers reject incompatible joins.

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


## Shared registry storage (SDK 0.41)

General structural/style commands explicitly detach the owning standard vector before erase_if. Untouched registries remain shared across immutable snapshots; existing atomic graph validation and history semantics are unchanged.


SDK 0.41 installs ParagraphRegistry with shared reference blocks. Structural
predicate deletion uses its private-rebuild erase_if operation rather than a
contiguous std::vector overload; unchanged paragraph objects remain shared. Core
controls cover block-boundary edits, immutable copies, iterators and foreign aliases.
