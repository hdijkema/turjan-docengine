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
body width equally and require room beyond both paddings. Nested tables and cell
page-break-before reject. Each placed cell and line retains canonical story identity.

hit_test restricts candidate lines to the containing cell when inside its rectangle,
including padding. selection_boxes resolves one owning story and rejects ranges
through tables/cells rather than flattening them. Geometry queries never reflow.
The table fixture checks whole-row pagination, cell growth/undo, right-column hits,
reversed/cross-cell selections and explicit oversized-row rejection. The original
four-page body fixture remains unchanged. Incremental pagination is still open.
