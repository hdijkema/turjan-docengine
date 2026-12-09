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

## Connected span increment (SDK 0.18.3)

The private span_page planner evaluates consecutive whole logical rows against
persistent canonical owner cursors. Terminal tails may grow only the last physical
row of a candidate; source_height retains the original measurement. split_spans
emits each intersecting owner once per page, including empty caret ownership and
nested header units. span_start shares first-group feasibility with lookahead.
Closed continuation borders also cover owners beginning on an earlier page.
Every connected row must opt in and fit fresh. Public ABI/model/checkpoint v20 are
unchanged; see TABLE-ROW-CONTINUATIONS.md and writer ADR 085 for exact limits.

## Vertical alignment increment (SDK 0.18.4)

CellFlow caches authored leading spacing and vertical alignment. origin normalizes
whole-cell measured slack; break decisions use natural extents. place_cell applies
center/bottom spare space after the physical frame is known and moves all chosen
nested geometry/header occurrences together. Single rows plan first, then emit;
spans reuse that emission. Exhausted owners retain aligned endpoint caret geometry.
Intact measurement, logical sizing and canonical IDs/bytes remain authoritative.
See TABLE-ROW-CONTINUATIONS.md and writer ADR 086 for contracts and Word evidence.

## SDK 0.18.5 behavior

Logical rows inside connected span bands may have several physical pieces.
source_height retains the original full measured height; continuation flags refer
to the logical row's occurrences. Independent source cursors outlive measured
height exhaustion, including blank minimum tails. Public structure layout/model
is unchanged. See TABLE-ROW-CONTINUATIONS.md and writer ADR 087 for the planner,
ownership, guards and host evidence.

## SDK 0.19.2: private recursive measurements

CellUnit additionally retains an immutable natural child TableRow via shared_ptr.
Copies share descendants; no pointers enter the authored graph, installed ABI or
checkpoint. Ownership is worker-local, acyclic and bounded by table depth 16.
Derived fragment units use remapped flat ranges and do not need retained natural
children. See [flow contract](../docs/TABLE-ROW-CONTINUATIONS.md) for reservation,
recursive profile guards and conservative packing limits.

## Measured spacing in CellUnit (2026-12-09)

Each direct paragraph line retains effective space_before/space_after from natural story measurement. These are worker-local geometry values, not authored properties or public wire data. Fragment copies retain them so keep grouping and first/last fragment spacing cannot reintroduce suppressed source amounts.
