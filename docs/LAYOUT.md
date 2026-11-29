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

Tables, anchored objects and inline fields currently reject from layout instead
of being silently dropped. Their canonical model/history is implemented, but
object painting, wrapping, table/frame/note flow and field convergence follow later.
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
