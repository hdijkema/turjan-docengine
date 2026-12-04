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
