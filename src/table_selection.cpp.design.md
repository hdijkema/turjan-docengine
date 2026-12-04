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
containing tabs/newlines/quotes. No document edits occur here. Anchors are
view-local and participate in canonical history mappings; explicit text selection
clears them. See [the complete contract](../docs/TABLE-SELECTION.md).

Typelior's table-selection model/native fixtures cover reverse endpoints,
independent editors, nested ownership, history and copy/format/delete scopes.
Spanning/merged topology and rich clipboard formats are not implemented.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

Rectangle normalization, selected root-story enumeration, TSV cell extraction
and top-left caret placement now use shared logical cell queries. Missing tracked
owners remain inactive. Unique owned-block traversal is still separate from
logical addressing, so future spanning coverage need not duplicate content.

## Spanning cells, SDK 0.11 (2026-12-04)

Selection closure includes full spans; owner enumeration avoids duplicate formatting/clearing. TSV leaves covered grid coordinates empty and emits nested content once. Merge/split use existing tracked registrations and one canonical transaction, so Undo restores original owner scope.
