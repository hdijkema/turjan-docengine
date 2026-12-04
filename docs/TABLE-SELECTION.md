# Structural table selection and properties (SDK 0.10)

## Ownership and data flow

`Document` remains the only canonical authority. `TextEditor` owns a view-local
structural selection separately from its ordinary single-story `TextRange`.
`TableCellRange` is a normalized, zero-based rectangle plus selection kind
(cells, rows, columns or whole table). Two collapsed tracked ranges identify its
endpoint cell stories through their first direct paragraphs. Row/column modes
expand against current dimensions; selection never authors a document revision.
Independent editors therefore share content/history but not selection.

`select_cells(table, firstStory, lastStory, kind)` validates membership and kind
before replacing anchors. It positions the existing text caret at the rectangle's
first cell, clears pending typing formatting and closes the typing group.
`select_table(kind)` expands the current cell. `select(TextRange)` explicitly
leaves structural mode. A removed owner resolves to no active rectangle; retained
tracked registrations allow structural Undo to reactivate that selection.
All editor and document operations require the owner thread.

## Commands and history

`selected_paragraphs()` recursively traverses the selected cells' owned blocks,
including nested grids. Character formatting aggregates/applies across that set,
including empty-cell default character styles. Host paragraph/style commands use
those IDs rather than manufacturing an invalid cross-story text range.
`selected_text()` returns row-major TSV, quoting fields containing tabs, LF or
quotes and doubling embedded quotes. This is plain text, not a rich table payload.

Delete/Backspace clears the selected cell contents while retaining cell stories
and grid dimensions. `Edit::clear_table_cells` validates all root IDs before
removing their nested tables, anchored objects and fields, then joins/empties each
root's direct paragraphs. Frozen snapshots keep their resources. Typing/paste
uses the same clearing transaction and inserts into the first selected cell;
it does not distribute TSV over cells. One Undo restores content/text carets,
but does not re-enter explicitly cleared structural mode after typing.

Band insertion uses the selected leading/trailing edge. Band removal deletes the
selected rows/columns in descending order within one transaction; the last band
removes its owner table. Structural Undo retains exact tracked endpoint mappings.
An invalid edit rolls back the complete transaction without partial publication.

## Table properties and geometry

`TableProperties` contains alignment (left/center/right), nonnegative left indent
in twips and UTF-8 title/description. Title is single-line, at most 4096 bytes;
description allows LF and at most 65536 bytes. Invalid UTF-8, NUL, CR, enum values
or negative indent reject. `Edit::set_table_properties` validates before assigning;
equal values are no-ops. Metadata is retained data, not a tagged-PDF/UIA claim.

Layout resolves preferred widths inside the available parent extent. Left-aligned
tables reserve their indent; center/right tables align their resolved extent in
the parent. Nested minima include a left-aligned child's indent. Existing
`LayoutCell` boxes remain the common source for text, pointer hits, raster and PDF.
These are in-flow tables; this property does not implement floating text wrapping.

## Package and qualification boundary

SDK 0.10 changes public `Table` and `TextEditor` layouts. Rebuild static consumers;
fltk-writer 0.1.3 requires 0.10. Core still needs neither FLTK nor SQLite. Typelior
owns menus, dialogs and conditional v11 payloads; older payloads remain readable.
Tests live in Typelior's model, recovery, native application and layout suites;
the installed engine consumer also constructs/queries a structural editor.
Merged spans and table split/join are delivered by SDK 0.11.1; see [TABLE-SPANS.md](TABLE-SPANS.md). Cell/row properties, repeated headers, row splitting, floating wrap,
rich clipboard and full Word/DOCX/performance/accessibility parity remain open.
