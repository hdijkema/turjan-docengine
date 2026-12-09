# Per-cell measured-unit continuation

This private module consumes already shaped measured rows. It does not discover
fonts, reshape text, mutate document history or perform GUI/IO work.

`CellUnit` is one direct paragraph line or one intact immediate-child table band.
It owns source-local index ranges into `TableRow` lines/cells/rows, avoiding borrowed
pointers during concatenation. `layout.cpp::table_rows` adjusts the ranges when
combining cell geometry. Deeper child geometry travels inside its owning band.

`flows` borrows those units for one call against an immutable snapshot. Each
`CellFlow` owns a cursor, margins and cached `BlockFlow` boundaries/constraints.
`origin`/`extent` retain inter-block gaps, repeat cell margins and allow space for
nested repeat headers. Trailing paragraph spacing occurs only with its last piece.
`link_blocks` uses a linear difference-array pass to reserve feasible keep-next
chains or tails. A table successor requires its headers and first complete data
band; a fitting kept child table reserves its complete group.

`legal_break` combines link/keep-lines/widow preferences with structural child
header constraints. `prefix` selects the largest fitting prefix. On a fresh body,
impossible links relax before paragraph preferences; child bands are never cut and
original headers never orphaned. `start_height` shares this calculation with main
page/header lookahead. Unsupported oversized bands fail rather than clip or loop.

`split_row` starts each piece with the root row and root cell frames. `emit_unit`
copies each chosen geometry slice, preserving ancestor-before-child cell ordering
and source identities. Continuations inside a child table copy its leading headers
with repeated flags. Main layout emission combines flags instead of clearing them.
Only root frames acquire continuation flags/source_height; child bands retain
logical height. `parent_caret` supplies an ink-free direct-paragraph caret when a
piece contains only nested rows or an exhausted sibling. Blank parent margins thus
remain in the parent story. `shift_line` also translates quarter-turn reference
frames. Completed layout owns final clipping/borders for all physical occurrences.

Cancellation propagates without publishing partial output. No public ABI, authored
model, checkpoint version or dependency changes in SDK 0.18.2. Exact/header outer
rows, vertical outer spans and rotated/center/bottom outer flows remain intact.
Nested bands (including child spans/rotated content) plus repeat prefixes must fit
fresh. Splitting inside such bands remains future work. See
[the flow contract](../docs/TABLE-ROW-CONTINUATIONS.md) and host nested_flow tests.

## Connected span increment (SDK 0.18.3)

The private span_page planner evaluates consecutive whole logical rows against
persistent canonical owner cursors. Terminal tails may grow only the last physical
row of a candidate; source_height retains the original measurement. split_spans
emits each intersecting owner once per page, including empty caret ownership and
nested header units. span_start shares first-group feasibility with lookahead.
Closed continuation borders also cover owners beginning on an earlier page.
Every connected row must opt in and fit fresh. Public ABI/model/checkpoint v20 are
unchanged; see TABLE-ROW-CONTINUATIONS.md and writer ADR 085 for exact limits.

Nonfinal span pages fill the remaining body by growing their last flexible logical
row. This permits whole units to consume otherwise wasted slack, particularly a
nested row with repeat headers. First-group lookahead computes the minimum feasible
group without forcing that fill. Final pages grow only for terminal tails.

span_start reserves max(first logical measurement, start_height of owners beginning
there). Every unfinished active owner must consume a prefix in span_page. This
keeps the original header with a feasible kept paragraph start; finished owners
still retain caret-only frames. Rejected page candidates never advance cursors.

## Vertical alignment increment (SDK 0.18.4)

CellFlow caches authored leading spacing and vertical alignment. origin normalizes
whole-cell measured slack; break decisions use natural extents. place_cell applies
center/bottom spare space after the physical frame is known and moves all chosen
nested geometry/header occurrences together. Single rows plan first, then emit;
spans reuse that emission. Exhausted owners retain aligned endpoint caret geometry.
Intact measurement, logical sizing and canonical IDs/bytes remain authoritative.
See TABLE-ROW-CONTINUATIONS.md and writer ADR 086 for contracts and Word evidence.

## Tall logical rows inside spanning groups (SDK 0.18.5, 2026-12-06)

Connected groups may now split inside an individual oversized auto/minimum row.
The planner tracks both a logical row index and its already placed measured-height
budget. A physical page can contain complete leading rows and a partial last row.
cell_slot sums only the selected physical pieces intersecting each owner's span;
canonical owners are emitted once per page, retaining their original row/row-span.
Only the chosen candidate advances the independent source-unit cursors.

Complete-row cuts remain preferred when they fit. Spare space before a genuinely
tall next row may start that row. Nonfinal pieces fill the body; terminal content
may grow the final row. Measured height is a budget, not an end-of-source marker:
after accumulated line/margin packing loss consumes that budget, row pieces keep
flowing until all terminal owners finish. This prevents stranded text and zero
height closure pages. LayoutRow.source_height retains the full original logical
measurement; continues_before/after describe each logical row's physical pieces.

An authored minimum larger than a page uses the same planner, including blank
height-only tails. Exact rows remain intact/clipped and every connected row must
opt in. Legal prefixes still honor keep/widow constraints and child bands remain
atomic. Rotated outer flow and splitting inside an oversized child band remain
explicitly unsupported. Public structures, authored graph and conditional v20
recovery are unchanged. Static consumers must rebuild for the behavior patch.

Host span_row_fragments tests exercise 50/600-line UTF-8 content, blank minimum
pieces, nested headers, source hit/selection, alignment Undo and PDF text coverage.
The native span_flow campaign also edits a continued part of an individually tall
row through two shared views. These injected events do not certify physical DPI,
multiple OS-window stress, global optimal pagination or full Word parity.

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

## SDK 0.19.2: reuse the planner recursively

can_split_row applies the same opt-in/exact/header/rotation gates recursively,
subtracting effective enclosing margins and each child's repeated header prefix.
prepare_nested borrows ordinary geometry; only oversized child bands get private
prepared storage. append_unit remaps flat index ranges after translation. Child
split_row output becomes ordinary parent units, preserving IDs/source_height and
all existing prefix/span/alignment/header emission logic. No second paginator or
public API is added.

Preparation is local, so lookahead/placement may recompute it. The natural child
measurement graph is immutable and acyclic, bounded by 16 levels; retained nested
geometry adds temporary memory. First capacity conservatively reserves a feasible
parent prefix; partial pages may leave slack instead of globally repacking. See
[flow contract](../docs/TABLE-ROW-CONTINUATIONS.md) and writer ADR 090 for explicit
Word inner-header differences, host evidence and remaining flow/stress gates.

The first prepared child also receives the actual remaining outer-page capacity. A regression requires feasible two-level text to start on that first page instead of being postponed solely because the child was budgeted for a fresh page. Deeper widow/keep constraints and later partial-page packing remain conservative.

## Contextual row fragmentation (2026-12-09)

flows and nested preparation read measured unit spacing for leading/trailing and group heights. Source style still supplies keep/widow flags. Natural layout and split-row lookahead therefore share the same effective contextual gaps without looking up neighbors in a fragmented story or changing source state.
