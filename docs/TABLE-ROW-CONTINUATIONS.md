# Bounded row continuations

Status: bounded first implementation, not complete Word table pagination.

## Authority and flow

`TableRowHeight::allow_split` is opt-in and defaults to false. It is authored
with the existing atomic `Edit::set_table_row_height` command and travels with
row height through insert/delete/refinement/split/join and history. Exact height
always stays intact and retains existing overflow clipping, even if permission
is true. Header prefix rows remain intact. A fitting `keep_together` table still
moves whole; an oversized kept table may use supported row continuations.

`layout.cpp::table_rows` measures canonical shaped lines once. Its internal
`detail::TableRow` is a measured band. `row_start_height` supplies the same minimum
first-piece requirement to header placement and preceding-paragraph lookahead.
`split_row` consumes a separate whole-line prefix per cell, retaining paragraph
IDs, story IDs, UTF-8 byte offsets, shaping, fonts and caret stops. Independent
cursors avoid assuming that differently sized fonts share a horizontal cut.
Only derived geometry is copied; no paragraphs/stories are added to the document.

Each nonfinal piece fills the available data body. Cell top/bottom margins repeat
on every piece; inter-paragraph spacing is retained at the next paragraph and
last-paragraph spacing is emitted only with its last line. Minimum height is a
minimum total physical row extent and must fit a fresh data body in this profile.
Whole lines plus margins must fit. Nonfinal pieces never slice a line. Each
unfinished cell must consume a prefix on every piece. This deliberately conservative
policy can move the start of a row to a fresh page.

`LayoutRow` and `LayoutCell` have `continues_before/continues_after` flags.
`LayoutRow::source_height` retains the unfragmented measured height; zero means
ordinary intact geometry. `table_row_heights` returns logical source measurements,
not the last physical fragment. Fragment frames reuse authored shared border
styles, with a closed frame per page. Short cells get an ink-free caret line at
their actual source end so clicking a blank continuation still targets that cell.

## Constraints and limits

Supported single-row flow: horizontal direct paragraphs, top/center/bottom vertical
alignment, automatic/minimum height, unequal cell line heights and horizontal
merged owners. Paragraph keep-lines is honored when the paragraph fits fresh;
widow control avoids one-line fragments where feasible. Since SDK 0.18.1, cell
keep-with-next chains reserve feasible successor starts as described below.
Impossible links relax before keep-lines/widow preferences on a fresh data body,
so an oversized or contradictory chain still makes progress.

Unsupported splitting: exact/header rows and quarter-turn flow. These bands
retain intact pagination when they fit; an oversized unsupported band fails
explicitly. Tall flexible logical rows inside spans and recursive oversized child
bands are supported by the later increments below. Existing cell page-break
rejection is retained. Floating placement and general Word-equivalent constraint
handling remain open. Permission is preserved even while a row uses an unsupported profile.

All layout builds privately against one immutable snapshot. Failure/cancellation
publishes no partial LayoutResult and makes no edit. Typelior preflights its Row
property draft before one expected-revision commit. Recovery v20 appends a complete
unique table-ID/row-count/boolean set after complete v19. Older defaults retain
historical bytes; no SQLite schema change is made. Static consumers must rebuild
for SDK 0.18.0 / writer 0.1.12. SDK 0.18.1 adds cell-link behavior with no further
public structure/ABI or recovery-format change.

## UI and verification ownership

Typelior owns the Row checkbox, translations, private draft and recovery.
Writer consumes derived pieces for paint/hit/selection/edit and shared views.
Fragment row handles and whole-table scaling handles on fragmented tables are
suppressed: page-piece size must never overwrite a logical row. Numeric source
properties and independent column resizing remain available.

Synthetic host tests cover model/history, persistence/malformed input, per-cell
line conservation, UTF-8 hits, blank-cell hits, selection across pages, repeated
headers, PDF/raster output and guarded unsupported profiles. Native two-view tests
exercise continuation click/edit/Undo and readonly. They inject FLTK events;
they do not qualify real OS drag/DPI transitions, long-duration performance or
live Word compatibility. See Typelior QUALITY.md for actual run results.

## Cell keep-with-next chains (SDK 0.18.1)

Paragraph links remain authored ParagraphLayout values; there is no duplicate
row-level flag. A terminal keep-with-next flag with no successor is inert.

The cell planner caches paragraph bounds, first required successor line counts
and forward chain endpoints. A feasible chain keeps each intermediate paragraph
with the minimum legal start of its terminal paragraph. A terminal keep-lines
paragraph that fits fresh is reserved whole; widow control otherwise requests
two starting lines where feasible. Legal-break checks also enforce the actual
widow/keep-lines boundary, so an invalid two-of-three split is never accepted just
because the cached lower bound fits.

For an oversized chain, the planner tries a local tail (one line, or two with
widow control) plus the successor start. It never splits a fitting keep-lines
paragraph merely to satisfy a link. Linked break intervals are combined with a
difference array: long overlapping chains do not cause repeated range scans.

On a partial page, a feasible group can move to the next data body. On a fresh
body, if no break honors links, the largest break respecting keep-lines/widows
is used; only if that is also impossible does the existing whole-line fallback
relax those preferences. Failure to fit a single line plus margins still rejects.
These priorities are explicit native behavior, not a claim of full Word parity.

Header and body keep-with-next lookahead call the same first-fragment calculation
as placement. Source IDs, byte offsets, shaping, paragraph gaps, line clipping and
cell margins remain authoritative. Layout does not change properties/history.
The existing Paragraph dialog and conditional v20 recovery already carry these
values, so no additional UI widget, dependency or format is introduced.

## Nested row-band continuation (SDK 0.18.2, 2026-12-06)

A top-aligned horizontal outer row with allow_split may contain nested tables.
Measurement records direct lines and immediate-child connected row bands as indexed
geometry slices. Independent cell cursors now consume those units without copying
source blocks. Child vertical spans, exact rows, aligned/rotated text and deeper
tables may travel inside an intact band. Each band plus the child's repeat header
prefix and containing cell margins must fit the fresh body after outer headers.

The original child prefix stays with its first data band. Later physical pieces
inside that child table repeat its headers, retaining IDs and repeated flags;
outer and inner headers can coexist. A fitting child keep-together group moves
whole when necessary. Paragraph keep-next before a child reserves its headers
and first band. No break slices a child band. Parent blank space gets a direct
parent-story caret even on a piece containing only child rows. Child frame heights
remain logical, while only outer frames gain continuation/source-height fields.

This behavior patch leaves public ABI/model and conditional v20 recovery unchanged.
Outer vertical spans and rotated/center/bottom outer cell continuation remain open,
as do recursively splitting an individual child band, floating placement and
independent Word parity. Synthetic native tests cover repeated child-header edits,
shared views and child separator dragging at three zoom scales; these are injected
FLTK events, not OS/DPI or long-duration certification.

## Connected vertical-span pages (SDK 0.18.3, 2026-12-06)

Connected outer data-row bands can now continue at whole logical row boundaries.
Every row in the connected band must allow_split, be auto/minimum and have a
measured height that fits the fresh body after headers. All outer cell flows must
be top-aligned and horizontal; child bands retain the existing atomic profile.
Exact/header rows and other alignments/directions remain intact.

The planner keeps one source-unit cursor per canonical cell. A candidate page is
a consecutive group of complete logical rows. Only owners intersecting that group
are emitted, once per page; a spanning owner retains its original row/rows identity
and cell continuation flags. Every unfinished active owner must consume a legal prefix. A candidate that
leaves no legal prefix is rejected in favor of a different whole-row cut. Owners ending on this page must
consume their remaining content. A terminal tail may grow only the page's final
logical row; if a cell ends earlier, a shorter candidate page is tried instead.
Candidates are evaluated without mutating cursors; only the selected page advances.

Measurement remains authoritative in LayoutRow.source_height, even if a terminal
row grows physically. Logical rows are emitted once and do not claim row-fragment
flags; cell flags describe owners spanning pages. Writer 0.1.13 suppresses row and
whole-table drag resizing for such flowed geometry, retaining numeric source
properties and independent column resizing. Closed continuation top frames reuse
the shared grid; repeated-header junctions are not painted twice.

Header/preceding-paragraph lookahead reserves the first logical row plus a legal
starting prefix for every owner beginning there. Initial partial-page failure moves to a fresh body. Impossible fresh
placements reject without publishing partial layout or changing source/history.
This deterministic bounded planner is not a global Word pagination solver: splitting
an individual oversized logical row inside a connected span, recursively splitting
child bands, other outer alignments/directions and floating placement remain open.
The authored graph, public ABI and conditional v20 recovery format are unchanged.

Nonfinal span pages fill the remaining body by growing their last flexible logical
row. This permits whole units to consume otherwise wasted slack, particularly a
nested row with repeat headers. First-group lookahead computes the minimum feasible
group without forcing that fill. Final pages grow only for terminal tails.

The first-prefix reservation includes feasible keep-lines/keep-next constraints;
it is not merely the height of an empty row frame. A one-column kept-paragraph
regression checks that the original header is moved before placement when the
remaining body cannot hold that start. Finished owners may emit caret-only frames,
but an unfinished active owner may not silently consume zero units on a page.

## Per-fragment vertical alignment (SDK 0.18.4, 2026-12-06)

Horizontal outer cell flow now supports top, center and bottom alignment in both
single-row continuations and whole-logical-row span pages. Alignment belongs to
the content actually placed in each physical cell occurrence. A short source is
still emitted once; it is not relocated to a later page or repeated as ink there.
Four bounded synthetic Word 16.0.20625 captures support this specific behavior.
They do not certify exact font metrics, row-height conversion or full pagination.

Measurement retains ordinary whole-cell alignment for intact rows. Fragment flows
cache authored leading spacing separately, so origin removes measured alignment
slack before prefix selection. Natural content extents, keep/widow constraints and
break points are therefore independent of alignment. Single rows plan all cell
prefixes before emission so final frame height is known. place_cell then shifts
the complete chosen flow by half/all spare inner height, including child frames,
child headers and quarter-turn reference frames. Root frames and logical heights
stay fixed. Exhausted cells get an aligned ink-free endpoint caret.

The same place_cell path serves connected spans. A fully fitting row retains its
original measurement/appearance. Exact/header rows remain intact; rotated outer
flow and oversized child bands keep their explicit limits. No public ABI/model,
new widget/dependency or checkpoint-version change is introduced. Existing cell
properties and v20 recovery carry the authored alignment unchanged.

The shared derived-data path is:

```mermaid
flowchart LR
    A[Canonical cell and authored spacing] --> B[Complete measured flow]
    B --> C[Normalized natural units]
    C --> D[Legal prefixes and physical frames]
    D --> E[Per-fragment alignment translation]
    E --> F[Shared clipping, hit, paint and PDF geometry]
```

Only derived coordinates change through this chain. The canonical graph and its
stored alignment, text, IDs and history remain unchanged by layout.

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

## SDK 0.19.0: cell policy and margins

Continuation flows now resolve live table-default margins through cell_margins.
No-wrap/fit still contribute one unit per explicit source line; existing keep,
widow, nested-band and logical-row policies apply. Fitting affects inline geometry,
not row/line height or canonical source. All fragment copies retain inline_scale.
New options/defaults use host checkpoint v21; older default profiles retain bytes.

## Recursive oversized child bands (SDK 0.19.2, 2026-12-07)

Oversized flexible nested rows now reuse the existing row/span fragment planner.
Every connected row at each participating level must opt in; exact/header rows
and rotated flows still cannot split. Effective owning-table cell margins and all
enclosing header prefixes reduce the child's fresh body before recursive planning.
A complete line plus margins must fit. Unsupported profiles fail without mutating
the snapshot or publishing a partially clipped document.

Measurement retains each child's natural TableRow (including its direct units) in
an immutable, worker-local shared_ptr. The graph is acyclic and bounded by the
existing 16-level nesting limit. Flat geometry is still the rendering/hit/PDF
contract. prepare_nested lazily rebuilds only bands with oversized children; ordinary
leaf/intact rows borrow their old measurement. append_unit remaps index slices
while translating geometry. Generated child fragments become ordinary parent
units, so existing per-cell cursors, repeated prefixes, span placement, alignment,
clipping and source-end carets remain authoritative. No second paginator, public
API, authored payload or checkpoint version is introduced.

Private preparation is local to each call; lookahead and placement may prepare the
same child separately. Natural nested geometry adds temporary memory; this is not
an incremental-layout cache or a new large-document performance qualification.
First-child capacity conservatively reserves a feasible preceding parent prefix.
Partial outer pages can leave unused space rather than repacking child fragments
globally. Canonical IDs, logical source heights and source bytes never change.

Typelior owns two/three-level, child/parent vertical-span, 60/600-line source,
header, hit/selection, edit/Undo, PDF and shared-native-view evidence. The native
all-level repeat-header policy is explicit: Word 16.0.20625 preserves these probe
sources but does not repeat the nested prefix on all data pages. Matching source
conservation does not certify identical fonts, page packing or DOCX roundtrip.
Rotated/floating outer flow, general interoperability and physical DPI/sustained
multiple OS-window qualification remain open.

The first prepared child also receives the actual remaining outer-page capacity. A regression requires feasible two-level text to start on that first page instead of being postponed solely because the child was budgeted for a fresh page. Deeper widow/keep constraints and later partial-page packing remain conservative.
