# Cell spans, merge and split (SDK 0.11)

## Canonical ownership

A Table still has logical rows/columns, physical column preferences and one unique
story per content owner. cells lists those owners by top-left anchor. Empty spans
retains the historical dense unit grid. Otherwise spans is parallel to cells and
each TableCellAddress contains row, column, rows and columns. Covered positions
resolve to that owner; there are no duplicated stories, hidden copies or GUI sidecars.
For a 2x3 grid with its upper-left 2x2 area merged, three owners cover extents
(0,0,2,2), (0,2,1,1) and (1,2,1,1).

validate_table_grid checks bounded explicit dimensions (at most 64x64), unique
nonzero owners, positive/in-bounds extents, sorted anchors and complete coverage
without overlaps/holes. Full validate_structure checks story/block/anchor ownership.
Point lookup resolves implicit units or explicit extents. table_rectangle expands
intersections until every touched owner is wholly included. Selection never
manufactures a cross-story TextRange. Extents/rectangle results are owned values;
operations run on the Document owner thread.

## Atomic edits

Edit::merge_table_cells closes a requested rectangle, retains its upper-left
owner and concatenates complete owned block sequences in anchor order. Paragraph,
style, nested-table, bookmark, field and attachment IDs/bytes remain unchanged.
Only redundant owning story IDs retire. Since live text anchors identify paragraphs,
content movement needs no destructive remove/insert text maps. Undo restores the
original immutable ownership snapshot; retained structural anchors then resolve
to the original cells again. A one-owner merge is a no-op.

Edit::split_table_cell accepts 1..64 requested rows/columns. Refine each shared
axis by request/gcd(request,current extent), capped at 64x64, so the target extent
partitions exactly. Unrelated owners span the refined units; their contents and
horizontal extents stay intact. The upper-left result retains all source blocks;
additional cells start empty and inherit paragraph/character/named style. Preferred
widths subdivide with exact integer remainder; impossible padding-only widths reject.
Automatic row heights can grow to fit the additional empty text cells. A 1x1 split
is a no-op, not an implicit unmerge or distribution of paragraphs across results.

Band insertion expands owners crossing its interior boundary and creates owners
only for uncovered new positions. Deletion shrinks crossing spans, reanchors
survivors and removes only owners with no remaining coverage. Existing recursive
cleanup and neighbor maps handle removed content; last-band deletion removes that
table. assign_table sorts and validates the draft and removes explicit extents
when the result is a unit grid. Exceptions roll back the entire Document edit.

## Editing and geometry

TextEditor uses span-closed rectangles and enumerates each selected owner once for
formatting/clearing. Copy is quoted TSV: owner content appears only at its anchor,
covered coordinates are empty fields. Tab walks unique owners in anchor order.
Merge keeps tracked registrations. Split retains the upper-left content/caret;
structural selection resolves its current extent, and Undo resolves the old one.
Read-only policy and native context/menu composition belong to fltk-writer/hosts.

Layout measures each owner's text/nested blocks at its combined column width.
Single-row content sets row minima; row-spanning content adds only missing height
to its row sum. Connected vertical spans form an indivisible page band. Larger
than-page bands reject under the existing unsplit-row profile; splitting rows/
spans across pages belongs to later pagination work. LayoutCell carries its logical
extent, one rectangle per owner. Shared boxes drive hits, selection, grid painting
and PDF. Nested minima distribute across a span in preferred-column proportions.
The unit-column geometry query supports separators/properties even if every
visible cell spans multiple columns.

## UI, persistence and compatibility

fltk-writer 0.1.4 exposes merge_cells/split_cell with readonly guards and current
geometry. Typelior supplies ribbon/context commands and an existing-native-controls
split dialog. Host layout preflight is private; OK commits once, Cancel does not
publish. Shared CSS/menus remain fltk-css responsibilities.

SDK 0.11 changes Table, TableCellAddress and LayoutCell layouts: rebuild all static
clients. Conditional host payload v12 adds complete keyed span records to the v11
scaffold. Old rectangular documents retain their previous byte profiles. Older
readers reject v12 explicitly; the host SQLite schema is unchanged. No DOCX engine
import/export implementation is implied by synthetic Word reference fixtures.

Model, recovery, native, installed-consumer and independent PDF tests live in
Typelior. Full DOCX/Word parity, row/header pagination, cell properties, border
styles/shading, floating tables, captions, accessibility and performance remain
separate milestones in its table plan.

## B.2 table split/join (SDK 0.11.1, 2026-12-04)

`table_split_allowed(table, row)` accepts interior row boundaries untouched by
vertical spans, within the 64x64 authoring profile. `Edit::split_table` retains the
upper table ID and creates a lower table ID, copying physical column preferences
and all current TableProperties. Unique cell stories move to the lower owner and
spans rebase; paragraph, nested-table, image, bookmark and field IDs stay intact.
The parent story gains one fresh empty paragraph between the two table blocks.
A live caret first registered in that paragraph undoes to the lower first direct
paragraph. Split across a vertical span rejects atomically; split that cell first.

`table_join_candidate(state, first)` resolves only the following table in the same
ordered parent story. It accepts directly adjacent blocks or exactly one empty,
unreferenced paragraph. It refuses a paragraph with bookmarks/fields/attachment
anchors, reserved paragraph 1, or the only direct paragraph in the parent story.
Column counts, the exact preferred-width vector (including automatic versus
explicit) and every current table property, including title/description, must
match. Combined rows cannot exceed 64. `Edit::join_tables(first)` retains the first
ID, moves lower owners/spans into it, retires only the second table record and
eligible separator, and maps separator carets to the lower first direct paragraph.
Nothing is concatenated/recreated as text. Undo restores exact ownership and gap.
Future header/row properties must participate in this compatibility policy.

TextEditor and fltk-writer expose split/join. Split uses the first selected row,
or the caret cell's anchor row. Structural endpoint registrations resolve the
current common table owner after split/join, including another editor. Endpoints
in different resulting tables are temporarily inactive, and become valid again
on Undo. Native readonly guards remain with fltk-writer. The host preflights
layout privately before invoking one view command; engine edits remain GUI-free.

No new persistence field is necessary: ordered story blocks, table records, cells
and v12 spans already encode the result. Conditional older byte profiles and the
SQLite schema stay unchanged. Current layout/PDF runs use the same owned blocks;
a split introduces the ordinary separator's vertical space, and joining recovers
the original geometry. Word equivalence is qualified only for recorded synthetic
cases, not arbitrary DOCX or pagination.
