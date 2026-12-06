# Initial headless layout profile

The optional turjan::layout component implements the first basic body-text
profile in step 3.1. It consumes immutable document/font input, produces canonical
line/page/glyph geometry and provides hit/selection queries without FLTK. It is
separate from the native viewport in step 3.2 and from a complete word processor.

## Calling the component

Enable TURJAN_BUILD_LAYOUT=ON when building the SDK (this also enables the
shaping target). An installed consumer requests COMPONENTS layout and links
turjan::layout. Supply exact font bytes through FontFace; family names alone
do not resolve installed fonts. Match family/bold/italic in FontBinding and provide
ordered fallback faces. No font is silently substituted or bundled by the engine.

```cpp
using namespace turjan;
FontFace regular(font_bytes); // Copies the host's exact bytes.
std::vector<FontBinding> fonts{{"Liberation Serif", false, false, {regular}}};
const auto source = document.snapshot();
const auto result = layout_document(source, fonts);
const auto hit = hit_test(result, 0, 1500, 1600); // Physical twips, zero-based page.
const auto selection = selection_boxes(result, {{{1, 0}}, {{1, 4}}});
```

Retain the result/snapshot while drawing or exporting. All geometry uses twips;
baseline y increases downward, while native font offset_y is subtracted. Viewport
zoom converts coordinates only and must never change logical line/page breaks.
Worker completion must compare the result's source identity/revision and selected
font/options with current inputs before publishing; no widget may use stale output
as geometry for newer content. Ordinary Document history/source bytes are unchanged.

## Implemented basic behavior

- One resolved character style per paragraph, explicit font faces and whole-
  grapheme ordered fallback. Uncovered text or absent style bindings reject.
- Bracket-aware paragraph bidi levels and line reordering (FriBidi), basic script
  itemization and directed HarfBuzz runs. Scalars, byte offsets, graphemes, glyph
  clusters and visual order are kept distinct.
- UAX14 opportunities, greedy line fitting and whole-grapheme emergency breaking.
  Final candidate boundaries are reshaped rather than cutting a ligature array.
- LTR explicit left tabs followed by periodic default stops, measured from the
  paragraph left-indent origin; first-line/hanging indents affect the first line.
- Physical left/center/right alignment and uniform word-space justification of
  soft-wrapped lines. Forced/last lines are not stretched by this first profile.
- Font ascender/descender/gap line boxes, additive before/after paragraph spacing,
  natural page flow and authored page-break-before without an extra leading page.
  Automatic page transitions suppress pending top spacing; excess spacing/line
  height and a single too-wide grapheme produce finite overflow diagnostics.
- LF soft breaks retain one paragraph, including trailing empty lines. Trailing
  ASCII spaces retain logical caret offsets but collapse visually at line end.
- Caret stops at valid graphemes, with GDEF ligature carets where usable. Internal
  subdivision without usable font carets is marked approximate. Bidi/wrap ambiguity
  remains explicit through the page/line/stop identity returned by hit_test.
- Logical selection ranges, including reversed and mixed bidi ranges, produce
  physical visual rectangles without reshaping or joining unrelated stories.

LayoutResult.profile records HB/FriBidi/grapheme data 18 and **line-break data 17**.
See ADR-028/029: this is a deliberate bounded initial profile, not a complete
Unicode 18 line-breaking or Microsoft Word compatibility claim.

## Deliberate boundaries

Basic rectangular tables now flow as described below. Anchored objects and inline
fields still reject instead of disappearing. Split/merged cells,
frame/note flow, object wrapping and field convergence remain later work.
RTL tabs and justified tabs reject explicitly in this first profile. The component
also rejects non-LF break controls (VT/FF/NEL/Unicode LS/PS) and discretionary soft
hyphens until their break/bidi/rendering semantics are implemented. Original text
is retained in the model; these controls are never silently ignored or rewritten.
The component
does not yet implement mixed styled runs, sections, lists, keep/widow/orphan rules,
exact authored line spacing, variable axes/features, hyphenation, optimal breaking,
incremental caching, a font discovery service or full script-extension tailoring.

Caret subdivision can be approximate; selection cells are advance geometry, not
glyph ink outlines. Full complex-script/font/editor behavior needs additional
fixtures. No 300-page latency/memory or non-Windows portability result is claimed.
DOCX import/export, Scheme/AI services and production recovery remain later phases.

## Evidence and output

[Typelior's installed layout suite](../../FLTK/typelior/tests/layout/README.md) checks
actual public API flow, fallback, bidi, GDEF/approximate carets, selection/hits,
spacing/indents/alignment, automatic/explicit pagination, fresh geometry after undo
and finite overflow. Upstream bidi conformance and libunibreak tests are separate.

An output bridge consumes the same LayoutResult for direct bitmap and PDF. The
pinned fixture produces 55/55/51/1 lines on four pages, independently checked with
Poppler/pypdf and visually inspected. It is a first canonical rendering proof, not
a finished PDF export API or a native FLTK page widget. The same data is ready for
the step 3.2 viewport without a second layout engine in its drawing code.

## Native consumer and cancellation

The optional [paged viewport](../../FLTK/fltk-writer/docs/VIEWPORT.md) now consumes this geometry, sharing it
with the bitmap/PDF renderer. layout_document accepts an optional stop token;
LayoutCancelled leaves input intact. This enables background latest-revision
layout, not incremental layout. Rich-profile limitations above are unchanged.

## Equal-column table profile

Tables fill the body content width with equal columns. Each cell has 108 twips
(5.4 pt) padding; the grid is 10 twips (0.5 pt). Existing paragraph shaping, tabs,
indents, alignment and additive spacing apply inside each cell. Row height is the
maximum measured cell height, including padding. Whole rows move to the next page;
rows taller than the usable page reject. Empty cell paragraphs retain caret geometry.

LayoutPage::cells records each placed rectangle and stable table/story/row/column
identity. LineBox::story associates text with its cell. hit_test confines a hit
inside a cell, including padding, to that story; selection_boxes never includes
another column. RGB and PDF paint the same clipped glyphs and grid. The result
profile adds equal-column-tables-v1 when a table is present. These dimensions are
derived profile rules, not newly stored per-cell authoring properties.

The Typelior table fixture produces 24 cells over two pages, checking whole rows,
text growth/undo and explicit invalid-input behavior. An independent Poppler/pypdf
check verifies text/font embedding, cell text envelopes and raster grid visibility.
At that initial checkpoint, merged cells, custom widths/borders, row splitting,
headers and structural selection were still open. Later sections and
TABLE-ROW-CONTINUATIONS.md describe their subsequent implementations and limits.

## Nested cell tables (2026-11-30)

The profile now supports tables inside cells up to 16 table levels. Each nested
table uses its parent's content width, applies the same equal-column/padding/grid
rules and stacks between parent paragraphs. Its total height grows the containing
row, which still paginates intact. There is no independent inner-row page split.
The layout guard also rejects deeper raw canonical models safely. Too-narrow
columns, oversized outer rows and cell page-break-before remain errors.

LayoutCell rectangles retain nearest story/table ownership, with owners before
descendants. Hit testing chooses the deepest containing cell. Rendering uses the
existing exact glyph positions, cell clip and shared grid; no alternate nested
renderer is introduced. Profile identity includes nested-cell-tables-v1.
Typelior produces a nested PDF/RGB fixture with before/after/sibling/inner text and
checks it through Poppler/pypdf independently. This is not split-row, merged-cell,
custom-width, rich table-wide selection or Microsoft Word compatibility qualification.

## Character spans profile

The character-spans-v1 extension resolves family/size/B/I per whole grapheme from
sparse direct values and paragraph defaults. Font fallback remains whole-grapheme;
directed runs also separate by actual binding and size. Body/cell flow, max font
line metrics, trailing-space metrics, glyph positions, caret hits and selection
boxes feed the same RGB/PDF renderer. Unstyled fixtures retain prior results.

Qualification covers Latin/combining text and the existing bidi/fallback profile;
new exact-face/size body/cell artifacts are independently inspected in PDF and
Poppler raster. Low-level scalar overrides inside a grapheme use its first-scalar
style. Context across differently styled runs in joining scripts is not qualified;
underline/color/highlight, inline objects/fields and typography refinements remain
later work. This extension is not Word parity or a representative performance
benchmark. Source geometry stays authoritative; UI themes never change it.

## Character appearance, SDK 0.4

See [character appearance](CHARACTER-APPEARANCE.md) for independent properties, complete typing
patches, clear/case commands, exact font metrics, script geometry and common RGB/
PDF/ink damage. Rebuild static consumers for changed public structures. Typelior
owns persistence and behavioral/output qualification.

## Book character typography, SDK 0.6

Tracking, horizontal scale, manual baseline position and kerning policy/threshold now participate in canonical styles, mixed selection, typing/history and common wrap/caret/ink/PDF geometry. Defaults preserve prior rendering; rebuild static consumers. See [properties, flow, limits and qualification](BOOK-TYPOGRAPHY.md). Typelior conditionally stores these additions in v7 payloads; SQLite remains a host concern.

## Current paragraph and architecture increment

See [current responsibilities and contracts](PARAGRAPH-FORMATTING.md) for SDK 0.7 line spacing, private host dialog composition, optional native numeric controls, recovery compatibility and explicit remaining architecture/performance work.

## Simple row continuations (2026-12-05)

[The row continuation contract](TABLE-ROW-CONTINUATIONS.md) documents the new
private table_pagination module, authored opt-in flag, per-cell cursors, repeated
margins, source geometry, constraints and guarded profiles. Engine owns all flow;
writer consumes geometry; Typelior owns native properties, recovery and tests.
SDK 0.18.0 requires rebuilt static consumers. Nested/vertical-span flow remains open.

## Cell paragraph links (SDK 0.18.1)

The existing row continuation planner now honors feasible keep-with-next chains
inside direct cell paragraphs. Cached intervals reserve successor starts/tails;
source styles and the existing Paragraph dialog/recovery remain authoritative.
Impossible links relax before keep-lines/widow preferences on a fresh body.
No API/ABI/dependency/format change accompanies this patch. See
TABLE-ROW-CONTINUATIONS.md for priorities and remaining recursive flow limits.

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
