# Paragraph analysis, full flow and geometry queries

ParagraphInput keeps original UTF-8, scalar-to-byte offsets, grapheme boundaries,
FriBidi types/levels, script/font items and libunibreak flags separately. LF remains
a soft break in one authored paragraph; its bidi type is treated as whitespace for
paragraph analysis and its line boundary is consumed explicitly. The paragraph's
brackets/embedding levels are resolved before choosing lines. Common/inherited
script items use the surrounding strong-script context of this initial profile.
Font fallback probes a complete grapheme and never sends half of a mark sequence
to a different face. Final contextual shaping also checks missing coverage.

line selects a UTF-8 interval, collapses trailing ASCII spaces, applies FriBidi's
per-line reorder to a local level/map copy, groups directed/script/font runs and
shapes them through shaping.cpp. Visual ranks order those logical runs; glyphs are
never reversed independently of their shaped clusters. LTR tabs and optional word-
space justification adjust physical advance geometry, with no renderer reflow.

geometry maps glyph cluster extents onto grapheme edges. GDEF ligature carets are
accepted only when count/order/extent match the grapheme subdivision, adjusted for
glyph x offset. Otherwise internal caret cells divide evenly and are explicitly
marked approximate. Logical offsets remain distinct from visual x and glyph index.

layout_document greedily measures valid Unicode break opportunities, then falls
back to whole-grapheme emergency breaks when an unbreakable item cannot fit. Even
an oversized single grapheme advances input and reports overflow. Font metrics
determine line boxes; authored indents, spacing, alignment and page-break-before
determine placement. Automatic page flow uses the physical page body, without
widow/orphan/keep or incremental caches. Each returned line owns its final glyphs.

hit_test chooses an existing line/stop geometrically. selection_boxes validates
same-story grapheme endpoints, selects logical cells, sorts visual cells and merges
adjacent rectangles. Neither query reshapes or mutates a document. Full candidate
measurement and linear lookups are intentionally simple and not a performance
qualification. Source snapshots/font bytes survive caller or Document lifetimes.

Installed Typelior scenarios cover natural wrapping/pages, explicit breaks, tabs,
soft/trailing empty lines, spacing/indents/alignment, bidi/fallback, GDEF/approximate
carets, selection/hits, fresh layout after undo, unsupported input and finite
overflow. Independent image/PDF checks qualify the same canonical output path.

The initial profile rejects non-LF break controls and soft hyphens before bidi/font
analysis. This prevents silently ignoring mandatory Unicode separators or omitting
a discretionary hyphen; authored source remains unchanged for later profiles.

## Worker cancellation

A per-call stop token reaches ParagraphInput. check_cancel throws the distinct
LayoutCancelled exception before work, between paragraph/scalar/grapheme analysis
steps and candidate line measurements. Existing successful geometry is unchanged.
There are no global mutable cancellation flags. Third-party analysis/shaping and
initial validation/segmentation finish before the next cooperative check.

## Shared paragraph flow for cells

paragraph_lines contains the existing Unicode analysis, candidate shaping,
greedy breaking, indents/tabs/alignment and local baseline geometry. Both body
flow and cell measurement use it, avoiding a second typography implementation.
The body caller retains ordinary spacing/page rules. Table rows measure each
cell's paragraph stack including spacing and 108-twip padding; the maximum is the
shared row height. A complete row moves to the next page if needed. A row taller
than the usable page rejects instead of clipping or looping. Columns divide the
body width equally and require room beyond both paddings. Cell page-break-before
rejects; recursive nested flow is described below. Each placed cell and line retains
canonical story identity.

hit_test restricts candidate lines to the containing cell when inside its rectangle,
including padding. selection_boxes resolves one owning story and rejects ranges
through tables/cells rather than flattening them. Geometry queries never reflow.
The table fixture checks whole-row pagination, cell growth/undo, right-column hits,
reversed/cross-cell selections and explicit oversized-row rejection. The original
four-page body fixture remains unchanged. Incremental pagination is still open.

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

## Mixed character style itemization

ParagraphInput now borrows the full immutable font binding vector. Each whole
grapheme resolves its first scalar's effective CharacterStyle, selects that exact
family/B/I binding and probes complete-grapheme fallback at its authored size.
Directed/script segments merge only when binding and size also match. Each shaped
run retains its actual font bytes and twip size; the renderer never interprets
paragraph styles or reshapes the text. Line metrics combine effective run ascenders,
descenders and gaps, including tabs and zero-advance trailing spaces. Empty lines resolve
their own character context. Both body and nested-cell paragraphs use this path.

paragraph_lines validates canonical spans. Styled layouts add character-spans-v1
to the profile; ordinary unstyled fixtures keep their original profile/geometry.
Caret/selection geometry still follows shaped grapheme/ligature clusters. Low-level
scalar style boundaries inside one grapheme use the first scalar's font rather than
splitting font fallback. Full layout remains the existing measured greedy profile;
no incremental-layout, Word equivalence or performance claim is added.

## Character appearance, SDK 0.4

Item/Segment borrows immutable effective style. Segments split when appearance
differs. Script size uses widened arithmetic; offsets contribute to ascent/descent.
Existing caret/page geometry remains canonical. Paint boundaries currently also
split shaping: cross-color kerning/ligatures need a separate future paint-run policy.

## Font tab and effect delivery (2026-12-01)

Coverage probing and final shaping agree on uppercase display. Synthetic small capitals
use mapped uppercase glyphs at 80% of authored/script size for lowercase graphemes;
original capitals retain their size. Items split when effective size differs. Hidden
segments retain zero-width logical caret/cluster endpoints while contributing no runs,
width or glyph metrics; hidden trailing spaces do not enlarge lines. Paragraph structure
and authored break controls remain structural. Default hidden visibility is omission,
with no show-hidden view policy in this slice.

## Book typography, SDK 0.6

ParagraphInput::line resolves nominal-size kerning policy, per-run scale/tracking and manual baseline shift. The previous visual run supplies tracking before the next visible non-tab segment. Raise/lower participates in automatic metrics, including empty/tab/collapsed-space cases; the same glyph/cluster list drives wrapping and selection/hit geometry.

See [complete contract](../docs/BOOK-TYPOGRAPHY.md).

## Paragraph/architecture increment (2026-12-02)

ParagraphInput::line derives authored height/leading from exact natural metrics, bypasses default 240 recalculation and records exact clipping. The existing paragraph_lines/table_rows/body flow all consume those boxes; no GUI reflow or separate table spacing algorithm is introduced.

## Paragraph pagination (2026-12-03)

Pagination reuses measured shaped lines and canonical caret boxes. Body look-ahead measures each paragraph/table once and releases consumed entries. Keep chains move when their required content fits a fresh page; an oversized chain reserves a feasible final fragment with its immediate follower. Explicit page breaks win. Widow control requests two lines before/after a split; impossible minima and oversized keep-lines relax to ensure progress. Tables retain intact outer rows and reject oversized rows; a preceding paragraph can stay with the first row. No independent screen/PDF flow is added. Full layout still runs for a revision; large-book incremental/performance qualification remains open.

## Preferred table widths (2026-12-04)

Preferred column resolution sums the authored widths, caps the extent to the
parent, fixes structurally constrained columns at nested minima and redistributes
remaining space proportionally. Cell origins accumulate resolved widths. Nested
measurement, line wrapping, shared boxes and intact-row placement use those same
values. Impossible widths reject explicitly. See ../docs/TABLE-WIDTHS.md.

## Structural tables, SDK 0.10 (2026-12-04)

Table rows reserve a left-aligned table indent before resolving widths; center/right alignment shifts the resolved narrow extent within its parent. Recursive structural minima include nested left indent. The same cell boxes feed text, hits, raster and PDF; this remains in-flow placement, not floating wrap.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

Nested column minima and row layout resolve each cell story through
 table_cell_at, sharing the same bounds/cardinality boundary as selection/edits.
Width/height placement and PDF output remain unchanged for rectangular input.
No merged row-height or spanning geometry is accepted by this increment.

## Spanning cells, SDK 0.11 (2026-12-04)

Measure unique owners at combined column widths, constrain row-height sums, and group vertically connected spans into indivisible page bands. Nested minima use preferred proportions. Each owner has one LayoutCell and content stream, shared with hit/ink/PDF. Automatic heights may expand; oversized connected bands reject until row-splitting work.

## Vertical cell alignment (2026-12-04)

After cell flows and span-constrained row heights are measured, top uses zero offset, center half the remaining height and bottom all remaining height. Offset every line/baseline and nested cell rectangle, excluding the fixed outer rectangle. This preserves borders/row heights and moves paragraphs/nested tables as one flow for screen, hit/caret/selection and PDF.

## Row heights (2026-12-04)

Initialize logical heights from authored values; content grows auto/minimum rows, never exact rows. Spanning deficits distribute only over flexible rows. An undersized exact area retains lines and records vertical overflow. After final page offsets, build a parent-table index and compute nested cell/line clips once. Hit testing prefers visible lines, selection clips to visible bounds, and zero-height content cannot steal outside hits.

## Table sections 1.2/1.3: sizing and cell geometry

Emit logical row geometry during recursive measurement, move it with nested/aligned flows and final page offsets, then clip against ancestors. Cell margins replace hard-coded content offsets; structural minima include each owned margin and nested grid. Relative widths use the parent content extent; RTL mirrors logical column locations. Intrinsic fit reuses paragraph_lines shaping and nested minima, not UI font metrics.


## Table appearance extension

Shared logical-grid border overrides and cell-owned shading are validated and remapped through structural edits. Completed layout resolves presets and visible segments; Cairo consumes that same geometry for screen/PDF. See docs/TABLE-APPEARANCE.md for bounds, inheritance, merge/split and verification contracts.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

## Repeated header increment (2026-12-05)

Copy measured leading bands at continuation boundaries, keep prefix with next band, reject impossible fits and resolve junction borders once. Copied rotated lines use shift_line; physical clips remain canonical.

See engine docs/TABLE-HEADERS.md and Typelior [table chapter](../../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) for contracts, qualification and open flow limits.

Keep-with-next lookahead reserves the complete header prefix and first data band,
matching table placement. Complex regression cases repeat merged, nested and
quarter-turn contents, and an all-header table stays together.

## Table flow and insertion increment (2026-12-05)

Whole-table measurement and preceding keep-with-next lookahead share the same feasible reservation. Oversized tables retain normal repeated-header band pagination.

## Simple row continuation increment (2026-12-05)

See [TABLE-ROW-CONTINUATIONS.md](../docs/TABLE-ROW-CONTINUATIONS.md) for the complete
contract. SDK 0.18.0 adds opt-in row split permission and derived continuation/
logical-height fields. The private table_pagination module owns independent
whole-line cell cursors; layout owns measurement, page/header placement and final
border/clip resolution. Default rows remain intact and older source values keep
their semantics. Rebuild installed static consumers; no new dependency is added.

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

## SDK 0.19.1: observed short fitting

Eight owned Word 16.0.20625 probes show that multi-cluster short text expands
through spacing, preserving natural glyph widths. ParagraphInput::line accepts
private derived fit_tracking; it adds a gap at visual shaping-cluster ends except
the final visible cluster, then reuses normal geometry generation. Combining groups
stay intact and cross-run spacing is counted once. Authored style/font height/source
remain unchanged. Long text still uses derived outline compression. Tab and
single-cluster fallback expansion are not covered by this Word observation.
The host offline baseline checks policy without Word; fixed-width noWrap remains
an explicitly recorded native difference. No ABI/model/checkpoint change.

## SDK 0.19.2: retain natural nested units

While table_rows measures child bands, retain their natural geometry and direct
unit ranges privately before flattening translated rows/cells/lines into the
parent. Immutable shared descendants avoid copying the recursive ownership tree
when measurements are copied. Canonical source and public result remain unchanged.
The row/span planner borrows ordinary bands and prepares oversized child bands
only when needed. See [flow contract](../docs/TABLE-ROW-CONTINUATIONS.md) for
memory lifetime, enclosing-capacity reservations and the bounded native policy.

## Modern relative table width (SDK 0.20.3)

`table_rows` passes the complete containing extent to the private shared
`table_width_budget`, before preferred-column fitting/minima. Left indentation
changes placement only in percent mode. Nested tables receive their containing
cell content width. Canonical cell positions still drive render/hit geometry;
no PDF-specific measurement rule is added. Ordinary automatic/physical fitting
keeps its existing behavior. Typelior's percent-width fixture and retained Word
baseline qualify the modern basis and explicitly retain outer-border deltas.

## Auto-height rotated-cell wrapping (SDK 0.21)

cell_inline_extent now caps unwrapped natural advance by the physical cell's
usable content width for auto/minimum rows. Authored minima can request more;
all-exact spans retain their explicit height budget and page bounds still apply.
Both table_rows and intrinsic column fitting use the same helper/current grid
span, so long rotated text does not force a small intact nested ancestor beyond
a page merely because it was measured as one long vertical line. Source text,
formatting and identities remain unchanged. Projection, hit/caret/selection and
rendering consume the same wrapped geometry. Oversized unsupported rows include
table ID, logical row, measured height and available height in their exception.

The owned cell-direction fixture checks complete UTF-8 source coverage, multiple
wrapped columns, inverse hit and a single intact page. Supplied local Word PDFs
motivate the correction; exact Word auto-height/width optimization remains open.

## Mixed structural selection geometry

The BlockSelection overload reuses existing exact text-selection geometry for
paragraph intervals. Selected table IDs project to their visible root cell
rectangles on each page; those rectangles include nested content once and respect
continuation clipping. The widget consumes these boxes for themed contrasting
selection ink. This does not change authored layout or PDF output. Reversed,
clipped, nested and ordinary selections retain separate canonical scope.

Mixed block geometry indexes selected paragraph byte intervals and table IDs once,
then projects each retained line/cell once. selected_line shares exact bidi/rotation/
clip/merge rules with ordinary text selection; it avoids rescanning all page lines
for each selected paragraph. Native/layout regressions qualify both paths.

## Resolved peer-height rotated frames (SDK 0.22.1)

Direct top-aligned rotated paragraphs now share one quarter-turn cell frame.
rotated_paragraphs advances paragraph before/after spacing across the columns,
retaining all logical paragraphs/runs; it does not stack another full-height
rotated rectangle vertically for every paragraph. Clockwise frames start at the
right of the cell's full usable cross extent, counterclockwise at the left.

Initial measurement retains the existing bounded intrinsic auto-height profile.
After horizontal/nested peer and vertical-span constraints resolve final row
heights, table_rows reflows eligible direct rotated paragraphs when that final
height exceeds the provisional budget. It removes only the obsolete direct
story's provisional horizontal-overflow issues before recomputing them. Real
remaining overflow is still reported; source text is never discarded. Rows stay
intact under the existing rotated pagination policy. Center/bottom physical cell
alignment and rotated stories containing nested grids retain their prior profile.

table_content_widths obtains the same resolved direct rotated columns from
table_rows and sums their physical cross-axis line heights plus paragraph spacing.
It does not restore the older per-paragraph intrinsic budget during AutoFit.
This extra measurement occurs only when eligible rotated cells exist. Ordinary
horizontal table sizing and the percentage-width reference geometry are unchanged.

Seven owned production-DOCX/native-PDF fixtures cover short/long/soft-break/multiple
paragraphs, both rotations, a nested owning table and a narrow cell with a tall
peer. They check exact frames, content-fit widths and retained geometry on DOCX
reopen. Actual Word captures retain column breaks and measured metric differences
in the host's offline baseline; no Word dependency enters normal engine builds.

This is scoped peer-height and paragraph-flow compatibility. Standalone rotated
auto-height, all rotated rows, exact/minimum Word row-margin/border interpretation,
physical center/bottom alignment and mixed nested/rotated story parity remain
open. Owned exploratory Word cases show it can keep a very short auto row and
let columns exceed its width; that clipping policy is not silently adopted here.

## Compact visible rotated auto rows (SDK 0.22.2)

For direct top-aligned rotated paragraphs in a single automatic row,
compact_rotated_flow first measures the largest unwrapped line height and probes
that inline extent with the ordinary rotated_paragraphs shaper. It accepts the
trial only if every column and glyph fits without any layout issue. Local trial
geometry/issues are discarded on failure; long/narrow text then uses the existing
bounded intrinsic extent. Explicit minimum/exact heights, spanning owners and
stories containing nested grids do not enter this compact path. Larger peers
still determine the final frame through the existing second measurement.

This matches the retained Word short auto-row control's five columns and 15 pt
inline span, with a 516-twip native outer row including its 108+108 margins.
Word's remaining border/origin differences are not erased from qualification.
Unlike Word cases that clip many overflowing columns, the compact path never
accepts a failed fit merely to match row height. Content-fit, PDF and inverse
viewport geometry consume the same canonical rows. It introduces no authored
property, XML/checkpoint field, global state or new dependency. A trial uses at
most one additional unwrapped and wrapped pass for each eligible paragraph;
whole-processor performance targets remain separate.

## Story-local contextual gaps (2026-12-09)

The private paragraph_spacings helper derives one measured before/after vector per body/cell story. Main flow, keep/lookahead, automatic row sizing, rotated cross-axis flow and rotated AutoFit use those values. Canonical before/after amounts remain unchanged. Contextual boundaries use the ISO max-minus-enabled-contributions rule; other boundaries retain the existing additive basic profile. Table/cell/story boundaries do not become paragraph adjacency.


## Single-level lists (2026-12-09)

Listed paragraphs place their first text line at the ordinary left indent; the hanging first-line offset reserves marker space. After pagination, source-order list_labels is resolved once, and generated runs are inserted into first-line paint data, including repeated table headers. Wrapping/pages never advance counters. Placeholder lines with no runs receive no marker. Narrow marker space reports horizontal overflow rather than altering authored text. Existing transforms/clips/rendering handle generated glyphs.


## Initial list direction boundary

paragraph_lines rejects an RTL bidi base for numbered/bulleted paragraphs until
label-side/tab geometry is modeled; ordinary RTL text remains supported by its
existing profile. The simple list increment does not silently paint an RTL label
on the wrong side.


## Explicit ligature policy (2026-12-09)

ParagraphInput passes effective per-segment ligature mode into RunProperties before shaping. The same glyphs/GDEF-derived or approximate caret geometry feed line wrapping, cell flow, hit tests, selections and renderer/PDF; there is no widget-side ligature substitution.

## Managed endnote geometry (2026-12-10)

ParagraphInput receives one optional immutable NoteFlow through body, recursive
cell, rotated-cell and intrinsic/autofit measurement. Managed U+FFFC items shape
resolved label text with existing font fallback/character paint and remain isolated
from neighboring runs. Line geometry assigns exactly the original source sides
and one source cluster; multi-character Roman labels never add editable offsets.
Canonical editing_boundaries supplies the same tailored Unicode segmentation as
the editor. Generated note prefixes contribute width/metrics before source offset
zero, but contribute no caret/selection cells.

The body and each endnote story share ordinary paragraph pagination. Derived block
order appends notes once in reference order, while line.story retains real owners.
Keep chains/contextual spacing stop at real story boundaries. Default separators
reserve 240 twips above the first note and continuation pages; no footnote page
reservation or Word separator-part fidelity is claimed. The result retains the
original Snapshot. Existing raster/PDF consumers paint its final glyphs and rules.

Generated prefix measurement uses natural paragraph leading; the real paragraph
applies authored line spacing exactly once after combining font metrics. Plain
paragraphs retain the direct Unicode segmentation path even in a note document;
only paragraphs with managed references need tailored editing boundaries.

## Managed footnote reservation (SDK 0.31)

footnote_texts measures each owned paragraph once with the same paragraph_lines
and story-local spacing. FootnoteFlow trials reserve footer height before main
paragraphs/rows are accepted. Feasible main-text keeps preflight successor reference
ranges together, so a heading cannot strand its footnoted successor. Fresh-page
widow pairs and note paragraph keeps use the existing bounded preferences.

Short footnotes stay whole with their reference when feasible. Long notes continue
in source order; impossible co-located starts may move later note starts beyond the
reference page. Each next_page finishes exactly one footer. At document end, raw
continuation pages drain the queue without finishing the previous page twice.
Before endnote flow or continuing a table, long footer carry drains first; ordinary
body text may share continuation pages. This conservative policy is not Word parity.

Whole-table/header-first-data keeps preflight joint note costs. Reference-bearing
table bands stay intact; oversized bands reject instead of losing notes in split
fragments. Repeated headers never clone note text. Existing nonreference row splits
remain unchanged. Source stories/carets, renderer, history and recovery are shared;
no new canonical field, public layout aggregate or painter is introduced.


## Default headers and inline pictures (SDK 0.33)

Picture items bypass font coverage for U+FFFC and reserve their exact physical advance/ascent, retaining atomic caret/cluster sides. Headers are measured once from their own paragraph styles and distance; their final bottom raises the body start when needed. Occurrences append after body pagination, preserving body/note order. Center/right tab fields measure following text/image advance before choosing the pen position.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


Image inputs are indexed once by paragraph/byte position per immutable job. Ordinary graphemes do not scan the object/bookmark registries; special editing boundaries are requested only for paragraphs owning note/image atoms. This avoids introducing a per-character object scan in note-heavy documents.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

ParagraphInput merges note/field display labels locally without adding fields to note allocation. Math uses generated glyph/rule boxes but one source cluster. Final pagination determines per-page header variant and field context, then paints editable page-relative frames with physical clipping. Frame hit testing first chooses the containing frame story. This initial profile rejects flowing-body page fields and unsupported frame wrapping/tables rather than guessing.


## Final memo integration

First/default header reservation is measured separately; next_page changes body_top/body_height and footer capacity. A complete chain of keep-next terminal cell paragraphs behaves as a fitting whole-table keep without changing canonical table properties. Grid/plain styles no longer invent conditional shading from tblLook flags; explicit cell fills and colored presets remain effective.


## Book compatibility increment (Windows profile qualified)

Hard page breaks split pagination constraints into authored segments; widow/orphan rules cannot move a break onto a spurious blank page. A trailing hard-break end marker retains its caret without advancing a second empty line on the new page. Inline image dimensions contribute structural cell minima. Body flow alone records float anchors and wide-frame exclusions; page_stories composes secondary ink.


## Structured-report compatibility (implementation in qualification)

A section transition changes the format of future physical pages without moving existing ink for a continuous boundary. Same paper and horizontal margins are required; vertical margins and section headers can vary. PAGEREF uses bounded fixed-point passes through field_pagination, with immutable source caches and explicit nonconvergence.


List-tab placement reserves the first line from the actual marker advance and authored tab suffix, including zero-hanging numbered headings; existing hanging layouts keep their anchor. A zero-height hard-break end marker does not count as occupied ink for a following page-break-before constraint.

## Equal-width text columns (SDK 0.37 / writer 0.19)

Equal-width text columns reuse the existing paragraph paginator at column width. Overflow advances a flow area before allocating another physical page; explicit page breaks skip remaining columns. Canonical source remains one body story. Column balancing only changes final-page capacity, and rich/section-changing column profiles reject explicitly.

A zero-height trailing page-break marker does not occupy a page for page-before constraints. Inactive count-one gap differences across sections never change flow or trigger the mixed-column rejection. Ordinary single-column lines skip horizontal translation work.


## Scientific document increment (SDK 0.38)

paragraph_lines optionally chooses the largest remaining horizontal band around square exclusions using actual source atoms and immutable shaping. Body placement trials paragraph-relative anchors at the current top; keeps/page moves reflow affected content. Page continuations remeasure from consumed canonical bytes, returning to full width after leaving a float. Existing full-width exclusions retain vertical displacement. Unsupported overlap combinations and generalized floating-object pagination are not inferred from this increment.


## Actual Word-reference correction

The default standalone oMathPara-derived atom receives derived display centering, independently of the paragraph alignment. Ordinary interparagraph before/after amounts now collapse through paragraph_spacings to the larger contribution; contextual same-style subtraction remains separate. These fixes follow the actual Word reference, not document-specific coordinates.


## Margin-relative sidebar increment

Margin-relative sidebars seed physical page-local exclusions from the preceding immutable trial. The first unseeded trial determines anchor pages, then the existing paginator reflows preceding and following body source around the boxes. Page fields and margin-anchor page assignments must converge together within eight trials. Object coordinates/anchors never move in source. Mixed vertical section margins and two viable simultaneous wrap sides remain explicit unsupported combinations in this bounded profile.

A paragraph starting before an excluded page also reflows its continuation when
entering that page. It must not be shaped only from the initial unobstructed band.


## Large-document increment (SDK 0.40)

The same complete paginator accepts a private worker-owned paragraph cache through NoteFlow. Eligible immutable paragraph measurements return value copies before page placement; floats, generated fields/markers and object-dependent paragraphs bypass reuse. Public layout_document remains uncached for equivalence checks. Solid paragraph bands use the available inline width and follow shared line height/clips. This increment reuses measurements, not complete page pagination.

Table column minima resolve inline-picture anchors to owning stories once per fitting operation. Border decoration reuses widths per actual table/row extent, rather than recalculating the same minima per row. Geometry rules and physical width inputs are unchanged.


## Immediate input refinement (SDK 0.41)

The ordinary one-column body/table profile records a FlowPoint before every body
block: page, y and emitted line/cell/row counts. Fields, lists, note/floating
objects, mirror margins, header/footer/section dependencies remain outside this
profile. `reflow_inline` starts before a preceding keep chain, reuses unchanged
spacing/image topology and the same paragraph/table placement loop, then stops at
an identical outgoing page/y. It retains the exact unchanged suffix and rebuilds
clipping/styled borders only for changed pages. Natural shaping diagnostics count
actual paragraph measurements. Work is bounded; failure falls back to the worker.
This does not replace the independently callable uncached paginator.


## Frozen natural measurements (SDK 0.41)

An ordinary worker publication freezes private cache lookup maps while sharing
immutable copy-on-write natural line payloads. The owner thread may read those
maps during bounded paginator restart; it never reads the mutable worker cache or
changes its counters. Exact source owner/text/style/context and font-generation
rules still apply. Changed/object-dependent paragraphs shape normally. The model
retains no cache. The existing worker payload budget remains 128 MiB; concurrently
retained old/new generations can coexist, and maps add source-proportional metadata.
No natural glyph arrays are duplicated merely by freezing a generation.

## Real floating table flow
Measure each floating table with the existing recursive `table_rows` path and its authored column widths. Derive a natural fitting rectangle at margin-relative placement; register its square text exclusion before body shaping and omit the table's block from ordinary y advancement. Append the same measured cells/rows/lines on the converged anchor page before numbering, clipping and shared-border resolution. Body text uses existing side wrapping/full-width displacement; normal tables reserve vertical space below a float. Reject overlapping floats, out-of-body/tall tables, non-body parents, multiple columns, footnotes, mirrored margins and section page changes in this initial profile. There is no overlay-only content or second table layout engine. Floating dependencies disable ordinary incremental flow until separately qualified; paragraph measurement reuse remains available.
