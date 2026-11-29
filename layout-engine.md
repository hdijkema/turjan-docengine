# Layout, typography and rendering

Current direction: an independent C++ engine (ADR-019). The initial optional
headless shaping/paragraph/page/geometry profile is now implemented and independently
qualified; see [LAYOUT.md](docs/LAYOUT.md) for its exact contract/limits. The current
FLTK paragraph-row view remains diagnostic, with the native paginated viewport next
in 3.2. Broader typography below is planned work; existing-engine findings are
research evidence, not a dependency silently linked into the component.

Resolve styles -> itemize script/bidi/language/fonts -> shape clusters -> calculate
break/hyphenation opportunities -> break paragraphs -> flow blocks/tables/floats/
notes -> paginate sections -> compose -> paint/PDF. Zoom must not change logical
line or page breaks. Physical measures are independent of screen pixels.

OpenDoc's typed integer twips are a useful existing unit. Fractional advances need
documented rounding boundaries; accumulated pixel rounding cannot drive pagination.
Record font bytes/version, OpenType features and language-data versions.

## Source findings

OpenDoc uses Parley/Fontique/Skrifa. Its actual `incremental` module has dirty sets,
paragraph galley caching, stabilization-based repagination and viewport facilities.
A complete dirty set is a correctness promise: under-reporting can reuse stale
paragraphs. Painting a subset of full layout does not bound memory; a separate
windowed path exists. `shape.rs` uses Parley's `break_all_lines`; that does not
establish Knuth-Plass optimization or Dutch automatic hyphenation.

Its **public SDK** lazily caches a ViewerDocument and rebuilds that viewer from
cloned model/resources after edits. The C ABI therefore does not currently give
incremental editing, caret geometry or hit testing. Underlying capability and
binding capability must be assessed separately.

Core caches blocks but explicitly says `dirty_from_page` is advisory; pagination
starts over. WordCraft caches paragraph layout by revision/geometry/environment;
`layout()` still runs whole-document passes, with bounded field/note/float retries.
This is not evidence of unchanged-page suffix reuse. AbiWord has document listeners
and layout objects, but those depend on view/graphics/application services.

## Incremental contract

WordCraft's `para/lines.rs` scans clusters until the current line fills and wraps
at available opportunities, rather than optimizing all paragraph breaks together.
Its `para/justify.rs` uses language-aware proofing hyphenation; the inspected
default data list does not contain Dutch.

Cache paragraph metrics and page continuation state by revision. Reshape dirty
paragraphs, resume at the earliest affected boundary and stop only when carried
state and next-page inputs match the old suffix. Styles/fonts/sections/numbering/
notes/total-page fields may invalidate much more than one paragraph. Bound global
constraint retries and diagnose non-convergence. Incremental output must equal
fresh layout after the same operations.

Test table width constraints, spans, split rows, repeated headings and notes.
Floats need anchors, exclusion contours, wrap sides and z-order; text boxes have
stories. Widow/orphan, keep-next/keep-lines and columns interact. Background work
publishes complete revision-tagged results only; begin serialized.

## Book-quality typography

Investigate paragraph-wide optimal breaking, Dutch hyphenation, variable-font axes,
optical sizes, hanging punctuation, baseline grids and controlled justification.
Separate a compatibility profile from a book profile: typographic improvements can
change pagination and must not silently alter an imported document's layout policy.

Reference: 138 x 221 mm, EB Garamond 11 pt, line advance 14.2 pt, top 18 mm,
bottom 23 mm, inner 15 mm, outer 20 mm, mirrored margins, Dutch text. Body:
103 x 180 mm, about 291.97 x 510.24 pt. **36 full line boxes require 511.2 pt**;
the distance between 36 baselines is 497 pt. Define first/last baseline and font
ascender/descender rules before requiring 36 lines. Do not fake the count by
changing line spacing. This is a planned acceptance fixture, not a passed result.

## Rendering/PDF

Use the same positioned glyphs for screen and PDF. OpenDoc has CPU raster/SVG and
a PDF font-embedding path. Bitmaps prove integration but cannot provide caret
geometry or efficient interactive redraw. A native FLTK surface can initially paint
engine tiles; cache by revision/page/DPI. UI dark mode must not change authored
colors or PDF output.

PDF acceptance needs selectable text, embedded subsets, ToUnicode, links, images
and mixed-script comparison. Font embedding permissions/licenses are separate from
code licenses. Use pinned font bytes; system fallback cannot provide deterministic
goldens. Cross-platform determinism remains to be measured.
