# Private measured-row pagination contract

Shared only by layout.cpp and table_pagination.cpp; not installed.
`TableRow` owns measured geometry and `CellUnit` ranges. Each unit identifies a
direct cell owner and canonical paragraph/table block. A paragraph unit is one
line; a child-table unit is one intact connected row band, including descendants.
Ranges are indexes, so value moves/copies do not invalidate them.

`can_split_row` gates the concrete supported profile. `row_start_height` and
`split_row` share first-prefix constraints and accept fresh capacity after outer
headers. `TableFragments::next_page` requests advancing before the first piece.
`shift_line` preserves rotated reference frames under vertical translation.

Returned pieces own copied geometry with unchanged canonical IDs/bytes. All source
references belong to the caller's retained immutable snapshot for the duration of
a call. Invalid/cancelled layout makes no graph edit and publishes no partial
result. See [flow contract](../docs/TABLE-ROW-CONTINUATIONS.md) and implementation
design for ownership, nested headers, keep constraints and explicit limits.
