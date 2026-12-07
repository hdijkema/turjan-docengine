# table_selection.cpp

Owns structural selection resolution and plain-text extraction, without GUI or
storage policy. `first_paragraph` identifies each endpoint's stable direct text;
`paragraphs` recursively enumerates owned blocks; `plain` serializes their content.
`select_cells` validates first, registers two collapsed live ranges, then repositions
the existing caret registration. `table_selection` resolves current endpoint
stories into a normalized rectangle and expands row/column/table modes. Missing
ownership produces an inactive selection rather than inventing another table.

`selected_cell_stories` returns only selected root stories in row-major order.
`selected_paragraphs` includes nested text for formatting; ordinary text selections
must remain in one uninterrupted story. `selected_table_text` quotes TSV fields
containing tabs/newlines/quotes. Selection and extraction do not edit the document; structural commands publish
through Document history. Anchors are
view-local and participate in canonical history mappings; explicit text selection
clears them. See [the complete contract](../docs/TABLE-SELECTION.md).

Typelior's table-selection model/native fixtures cover reverse endpoints,
independent editors, nested ownership, history and copy/format/delete scopes.
Spanning/merged topology and table split/join are implemented; rich clipboard
formats and professional table pagination remain separate.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

Rectangle normalization, selected root-story enumeration, TSV cell extraction
and top-left caret placement now use shared logical cell queries. Missing tracked
owners remain inactive. Unique owned-block traversal is still separate from
logical addressing, so future spanning coverage need not duplicate content.

## Spanning cells, SDK 0.11 (2026-12-04)

Selection closure includes full spans; owner enumeration avoids duplicate formatting/clearing. TSV leaves covered grid coordinates empty and emits nested content once. Merge/split use existing tracked registrations and one canonical transaction, so Undo restores original owner scope.

## B.2 (2026-12-04)

split_table uses selected first row/caret extent; join_table uses caret owner. table_selection resolves endpoint paragraph stories to their common current table. Reparenting therefore preserves independent window selection and exact Undo without changing text anchors. A selection crossing a split is inactive until its owners share a table again.

Qualification lives in Typelior: table_topology.cpp, SQLite reopening, native shared views and table layout/PDF cases.

## Vertical cell alignment (2026-12-04)

Structural alignment enumerates each root owner once, independently of recursive paragraph formatting. A caret resolves its containing cell. Queries read the current shared snapshot, so mixed scope, independent windows, Undo/Redo and no-op edits use canonical state.

## Row heights (2026-12-04)

Row commands resolve the same closed logical selection rectangle as other table commands, using a caret cell span when no structural rectangle exists. Each requested row is applied inside one edit; queries detect mixed values across shared views.

## Mixed interval projections

Existing recursive paragraph and plain-text traversal additionally accepts a
bounded story-block interval. selected_paragraphs includes each selected table's
owned text once in source order. selected_document_text preserves row TAB and
paragraph/row LF separators, clipping only direct paragraph boundary bytes.
Selecting a grid clears mixed block scope; both remain view-local and mutually
exclusive. No persistence or clipboard dependency enters the core.
