# Simple row continuations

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

Supported: one logical outer row, horizontal direct paragraphs, top vertical
alignment, automatic/minimum height, unequal cell line heights and horizontal
merged owners. Paragraph keep-lines is honored when the paragraph fits fresh;
widow control avoids one-line fragments where feasible. Impossible preferences
relax on a fresh data body to guarantee progress, as in ordinary paragraph flow.

Unsupported splitting: exact rows, header rows, vertical spans, nested tables,
quarter-turn text, center/bottom alignment and cell keep-with-next chains. Such
bands retain intact pagination when they fit; an oversized unsupported band
fails explicitly. Existing cell page-break rejection is retained. Floating table
placement, recursive cell flow and general Word-equivalent constraint handling
remain open. Permission is preserved even while a row uses an unsupported profile.

All layout builds privately against one immutable snapshot. Failure/cancellation
publishes no partial LayoutResult and makes no edit. Typelior preflights its Row
property draft before one expected-revision commit. Recovery v20 appends a complete
unique table-ID/row-count/boolean set after complete v19. Older defaults retain
historical bytes; no SQLite schema change is made. Static consumers must rebuild
for SDK 0.18.0 / writer 0.1.12.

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
