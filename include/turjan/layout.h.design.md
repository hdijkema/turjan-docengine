# Initial canonical paragraph/page layout API

The optional turjan::layout target consumes a retained immutable Snapshot and
explicit FontBinding fallback lists. Bindings match the authored family/bold/italic
request; bytes are provided by the host, never discovered through FLTK or an OS
font picker. Size stays in authored twips. LayoutOptions supplies explicit language,
base direction and the default tab interval; these are part of result identity.

LayoutResult owns the source snapshot and page/line/run/cluster/caret geometry.
Each ShapedRun retains the exact immutable font bytes/face. Glyph advances may
include basic word-space justification applied by layout. Coordinates are physical
twips, x-right/y-down, except the underlying y-up font offsets: a painter subtracts
offset_y from the line baseline. The result has no viewport/DPI or GUI resource.

CaretStop offsets are logical paragraph UTF-8 boundaries. A logical position may
have different stops at a bidi or wrapped boundary; Hit records the particular
page/line/stop. Internal ligature subdivision is marked approximate when usable
GDEF font carets are unavailable. ClusterBox maps individual grapheme cells for
selection painting; adjacent visual cells can be merged without assuming logical
and visual order coincide. Collapsed trailing spaces retain offsets but zero width.

layout_document rejects unsupported rich topology/inline fields, missing style
bindings or uncovered text rather than silently flattening/substituting it. Oversize
graphemes/lines terminate with explicit horizontal/vertical overflow issues. It
never edits source/history. A view must compare source identity/revision before
publishing a worker result. hit_test and selection_boxes use only stored geometry.

See docs/LAYOUT.md for the exact first profile and remaining typography limits.
Typelior owns installed API scenarios, bidi conformance, canonical image/PDF output
and an independent PDF verifier. This is basic full layout, not incremental layout,
an interactive paginated FLTK view or arbitrary Word compatibility.

## Cooperative cancellation

layout_document now accepts an optional std::stop_token after options. Cancellation
throws LayoutCancelled without mutating input. This is a source-compatible call
extension but changes the experimental C++ symbol: rebuild installed consumers.
LayoutSession uses this boundary to coalesce work across shared views. Stop checks
surround decoder/grapheme/itemization, line fitting and paragraph operations;
third-party calls are not forcefully interrupted.

## Basic rectangular table geometry

LineBox::story identifies body/cell ownership. LayoutPage::cells contains LayoutCell
values: table/story IDs, row/column, physical rectangle, padding and border in twips.
This is derived geometry, owned with LayoutResult, never persisted authored state.
Consumers of experimental 0.1 must rebuild after these public structure changes.

Basic tables occupy the body content width, divide it into equal columns, use
108-twip padding and a 10-twip grid, and measure row height from all cell paragraphs.
Rows paginate intact. Oversized rows, excessive nesting, cell page-break-before,
anchored objects and inline fields reject explicitly. hit_test first resolves the
containing cell; selection_boxes accepts one story and excludes unrelated columns.
Tests cover the installed API and independent multi-page raster/PDF output.

## Recursive cell table flow

table_rows measures equal-column rows recursively, retaining local-y cells/lines.
Each outer cell supplies its content width (excluding its two 108-twip paddings)
to a nested table. Nested rows stack between parent paragraphs and contribute to
the parent's measured height. Shared outer-row height includes all nested content.
Only outer body rows paginate; an oversized containing row still rejects rather
than splitting/clipping nested content. A seventeenth table level rejects even
for a raw valid model that bypassed the editor's guard. Cell page breaks and too-
narrow columns remain explicit errors.

LayoutCell ordering places an owner before its descendants. hit_test scans cells
in reverse to choose the deepest containing rectangle, then considers only that
story's lines. Parent padding/paragraph hits remain in the parent story. Existing
selection queries still require one story; no cross-cell projection is invented.
Line/cell positions feed unchanged Cairo grid/clip and native dirty-region paths.
Rows/lines are moved from temporary measurement vectors, avoiding glyph-array copies.
The result profile adds nested-cell-tables-v1 when a cell contains a table.

The independent fixture verifies two inner cells inside an outer cell with text
before/after and an adjacent outer cell. It checks containment, deepest hits,
selectable PDF text and independent raster envelopes. Native tests compare partial/
full paints after nested growth/undo. This is still full background layout, not
incremental pagination, split-row support or a Word fidelity qualification.

## Character appearance, SDK 0.4

PlacedRun retains its effective authored CharacterStyle and twip baseline_shift.
Script shapes at 65% size; super shifts -35% and sub +20% of authored size. Renderer
and ink consume this immutable geometry, not toolkit font measurements.

## Paragraph/architecture increment (2026-12-02)

LineBox appends clip_to_line for exact spacing. Height/baseline are shared by body/cell flow, selections/hits and output. Consumers must rebuild for SDK 0.7.

## Preferred table widths (2026-12-04)

table_column_minimums(state,table) is a pure geometry query over a valid snapshot.
It returns twip minima including nested grid/padding requirements, rejects unknown
IDs/excessive depth, and loads no fonts or widget state. The view uses these exact
constraints when clamping a separator gesture. Shared LayoutCell boxes retain
unequal physical columns for all output/hit/selection clients.

## Spanning cells, SDK 0.11 (2026-12-04)

LayoutCell appends logical rows/columns. The public table_column_widths query resolves unit widths inside an already available extent, enabling hosts to edit widths even when visible owners span columns. Static clients rebuild for SDK 0.11.

## Row heights (2026-12-04)

LineBox and LayoutCell retain optional final-page vertical clips. visible_vertical_bounds intersects line boxes or resolves cell ancestor clipping; a zero extent means hidden, retained content. Consumers must use this geometry for hit/selection/caret, and rebuild for changed public layouts.

## Table sections 1.2/1.3: sizing and cell geometry

LayoutPage now retains logical LayoutRow geometry independently of merged cell rectangles. table_row_heights resolves every logical height across pages. table_content_widths measures unwrapped canonical paragraph/nested requirements using explicit fonts, fits structural minima to a parent and returns authored twip preferences.


## Table appearance extension

Shared logical-grid border overrides and cell-owned shading are validated and remapped through structural edits. Completed layout resolves presets and visible segments; Cairo consumes that same geometry for screen/PDF. See docs/TABLE-APPEARANCE.md for bounds, inheritance, merge/split and verification contracts.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

## Repeated header increment (2026-12-05)

Line/cell/row repeated flags identify derived visual occurrences with unchanged canonical IDs.

See engine docs/TABLE-HEADERS.md and Typelior [table chapter](../../../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) for contracts, qualification and open flow limits.

## Simple row continuation increment (2026-12-05)

See [TABLE-ROW-CONTINUATIONS.md](../../docs/TABLE-ROW-CONTINUATIONS.md) for the complete
contract. SDK 0.18.0 adds opt-in row split permission and derived continuation/
logical-height fields. The private table_pagination module owns independent
whole-line cell cursors; layout owns measurement, page/header placement and final
border/clip resolution. Default rows remain intact and older source values keep
their semantics. Rebuild installed static consumers; no new dependency is added.

## Cell paragraph links (SDK 0.18.1)

Keep-with-next no longer excludes a direct-paragraph row. ParagraphFlow caches
link flags and endpoints; link_paragraphs reserves feasible chains/successor starts
or a feasible long-paragraph tail. A difference array produces constant-time break
barrier lookups. prefix relaxes links before keep-lines/widow preferences on a
fresh data body when keeping everything is impossible. A terminal link is inert.
row_start_height shares those decisions with header/body lookahead. Existing
source IDs, bytes, ABI and recovery profiles are unchanged. See
engine docs/TABLE-ROW-CONTINUATIONS.md and writer ADR 083 for the exact contract.

## Nested continuation, SDK 0.18.2

Measured CellUnit index ranges let the private table_pagination planner move intact
child row bands between outer-row pieces. Nested repeat headers, keep-together,
source identities and parent caret ownership share canonical geometry. Main
emission preserves nested repeated flags. Public ABI/model and checkpoint v20 are
unchanged; static consumers must rebuild for the behavior patch. See engine
TABLE-ROW-CONTINUATIONS.md and writer ADR 084 for the precise profile and limits.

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

## Derived direct-cell wrap/fit (SDK 0.19.0)

paragraph_lines accepts optional cell policy. Ordinary paragraphs retain the old
line breaker. No-wrap and fit use one source segment per explicit LF; fitting has
precedence over automatic wrapping. Native fitting scales each chosen line to its
inner inline extent, including glyph advances/offsets, run positions, clusters and
caret stops; font height and authored style/scale remain unchanged. PlacedRun's
inline_scale separately carries the outline matrix factor to Cairo and ink bounds.
A zero-width/empty segment keeps ordinary caret geometry. All source bytes remain
canonical; no character formatting is rewritten to achieve fit.

The renderer consumes the same derived glyph geometry for searchable PDF, raster,
selection/carets and invalidation. The writer compares inline_scale in same_ink.
No-wrap horizontal ink is clipped at its cell frame, while source text is retained.
Rotated direct text uses the same inline policy before quarter-turn projection.
Nested tables keep their own flow/options, and existing continuation units remain
whole lines/child bands. Live default margins resolve before both sizing and flow.

This is a native horizontal-fit profile, not a certification of Word's exact
inter-character fitting algorithm, automatic table noWrap exceptions or DOCX
roundtripping. Larger unsupported atomic nested/rotated continuation limits remain.

## SDK 0.19.2 contract clarification

Oversized flexible nested rows now use the same recursive opt-in row/span profile. Every enclosing margin/header prefix reserves capacity; canonical source and logical heights remain unchanged. Exact/header/rotated split profiles still reject when they cannot travel intact. Native repeats headers at every nesting level, which differs from the observed Word nested cases. No public type or signature changes. See the continuation contract and host qualification for conservative packing and test scope.

## Mixed structural selection geometry

The BlockSelection overload reuses existing exact text-selection geometry for
paragraph intervals. Selected table IDs project to their visible root cell
rectangles on each page; those rectangles include nested content once and respect
continuation clipping. The widget consumes these boxes for themed contrasting
selection ink. This does not change authored layout or PDF output. Reversed,
clipped, nested and ordinary selections retain separate canonical scope.

The mixed overload indexes selected paragraph intervals/table IDs, then traverses
retained page lines/cells once. It shares selected_line projection/merge/clip
semantics with ordinary text selection rather than repeatedly scanning page
geometry per paragraph. This is a bounded implementation property, not a measured
300-page latency result.

## Resolved rotated peer frames, SDK 0.22.1

The existing layout/content-width APIs use shared direct top-aligned rotated
paragraph frames and re-evaluate them after larger peer/span row heights resolve.
Paragraph spacing advances across columns. No public type, snapshot, IDs, edit
history or file format changes. The implementation design records the retained
standalone auto-height and mixed nested/alignment limitations.


## Single-level lists (2026-12-09)

PlacedRun.generated marks derived list-label glyphs. These participate in normal paint/ink/PDF processing, but are absent from canonical text clusters and caret stops. Public aggregate changes require rebuilding engine 0.25/writer 0.7 consumers together.

## Endnote layout profile (SDK 0.30)

Managed LTR endnotes add derived inline numbers and owned-story paragraphs to the
same LayoutResult. Generated PlacedRun text may differ from source bytes; LineBox
carets/clusters remain the authority for source extents. Note body prefixes have no
source cells; note-body lines carry their canonical story IDs. Default separators
reuse retained border geometry. Footnotes, bidi/page-dependent/legacy/hidden notes,
other objects and note tables remain explicit admission limits. No aggregate field
or recovery representation changes.

## Footnote layout profile (SDK 0.31)

Managed primary footnotes now reserve page-bottom/beneath-text space before main
flow placement. Original note paragraphs continue across pages; generated prefixes
and separators share retained glyph/rule output. Feasible short notes stay with
their reference; impossible co-located starts relax later starts in source order.
Reference-bearing table bands stay intact; oversized bands reject. Page counters,
explicit note page breaks and previous bidi/hidden/legacy/note-table limits remain.
No public type or recovery representation changed. See the private FootnoteFlow
design and host QUALITY for actual qualification, not general DOCX/Word parity.


## Default headers and inline pictures (SDK 0.33)

InlineImage retains object ID, immutable pixels, physical width/height and x position on its LineBox; top resolves from baseline minus image height. Header lines retain their real story ID and repeat physically without duplicating editable source. Renderer and hits consume the same geometry.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

InlineRule retains mathematical overbar geometry relative to the line baseline. Runs and rules share immutable retained line placement, clipping and Cairo screen/PDF paint; equations occupy one atomic source cluster despite multiple generated glyph runs.


## Book compatibility increment (Windows profile qualified)

LineBox retains a consumed hard-break flag. LayoutPage.frames holds authored rectangle ink independently of cells; InlineImage retains center rotation. All are derived physical geometry, not a second document model.


## Structured-report compatibility (implementation in qualification)

LayoutPage.display_number is a final section-aware label, distinct from physical index and authored cached text. PAGEREF layout stabilizes before this immutable result is published.

## Equal-width text columns (SDK 0.37 / writer 0.19)

Retained body lines identify their physical text column. This is derived geometry, never canonical paragraph text or a new story; pointer/keyboard consumers use it with the authored column count/gap.


## Large-document increment (SDK 0.40)

LineBox retains an optional absolute paragraph background band with its RGB fill, independent of character highlight. Worker result counters describe measured/reused paragraphs and bounded cache payload; they are derived diagnostics, never canonical serialization.

## Immediate typing increment (SDK 0.41)

Individual LayoutPage geometry vectors now use SharedVector, allowing complete result copies to retain unchanged page payloads. Mutable page access detaches the owning payload; immutable snapshot/input ownership and canonical geometry remain unchanged.


LineBox run, caret and cluster vectors also use immutable shared values with
mutable detachment. Replacing one page line therefore shares the other lines'
shaped glyph payloads instead of deep-copying them. This is derived layout state;
canonical UTF-8, source offsets and serialized formats are unchanged. Static
consumers must rebuild for the SDK 0.41 ABI. Existing vector borrow rules apply.
