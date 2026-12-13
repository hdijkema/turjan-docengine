# Cairo/FreeType rendering implementation

PageRenderer::Data owns a list of exact FontFace identities and Cairo faces.
cairo_face allocates a FreeType library/face backed by an owning FontFace copy.
Cairo user data owns that backing until Cairo releases its final cached face,
preventing a delayed PDF/scaled-font cache from borrowing expired font bytes.

paint consumes canonical PlacedRun glyph IDs, advances, offsets and baselines.
cached_face, placed_glyphs and font_options are shared with ink_bounds, which
measures Cairo glyph extents on a recording surface. Bearings are relative to the
first positioned glyph, so its origin is restored before converting to page twips.
Run bounds are unioned; invisible glyphs/empty lines contribute no dirty area.
This uses actual outlines rather than declared ascent or line height, so raised
accents and overhangs remain included. Device antialias padding belongs to callers.

paint accepts a temporary RasterPalette for paper/ink. The ordinary raster entry
forwards the unchanged default palette, and PDF uses that default too. The explicit
overload rejects nonfinite/out-of-range RGB values before allocating a surface.
It changes only Cairo source colors, sharing glyph positions/faces/font options;
antialiasing is therefore correct for either selected or ordinary text. No selected
range, theme state or UI type enters the engine. Typelior's output test checks
explicit palette pixels/rejection and independently verifies unchanged normal PDF.
Twips become points by division by 20; physical y-down coordinates negate HB's
y-up offsets. UTF-8 logical cluster groups and the RTL flag preserve associations
in PDF. Rasterization changes only the device transform and region origin.
It converts Cairo opaque RGB24 words to owned RGB bytes without endian-dependent byte
assumptions. Each request is limited to 16M pixels and 16384 pixels per dimension.
PDF writes through a filesystem-aware C++ stream for Windows Unicode paths.

No renderer state is global except an immutable Cairo user-data key. Renderer
instances belong to one thread. The face cache retains faces seen by that owner;
viewport sessions have a fixed finite font plan. Public failures are exceptions.
Typelior tests/layout verifies four-page bitmap/PDF geometry, exact text and font
embedding independently with Poppler/pypdf. tests/viewport compares actual FLTK
screen output. Tests qualify the declared basic body profile, not all scripts/PDF.
The output test also raises a glyph outside its nominal line and verifies every
nonwhite raster pixel lies within measured ink plus antialias padding.

## Canonical table grid and clipping

The renderer paints existing positioned cell glyphs inside a Cairo save/clip/restore
for the matching LayoutCell rectangle. It rejects a cell line without a matching
cell box. All cell rectangles are accumulated and stroked once using the canonical
10-twip grid, after text. Both RGB and PDF use this same geometry and exact fonts.
RasterPalette supplies temporary UI ink/paper only; default PDF output is unchanged.
ink_bounds remains a conservative raw glyph-outline bound, which can exceed its
cell clip. The independent table PDF test checks text, embedded fonts, cell envelopes
and grid ink against direct RGB; no shaping or layout is duplicated in the painter.

## Exact variable outlines

cairo_face queries FT_MM_Var for faces with explicit design coordinates, initializes
all axes to defaults, overrides matching retained tags and calls
FT_Set_Var_Design_Coordinates before creating the Cairo face. A scoped deleter owns
FT_MM_Var; Backing/Cairo user-data retain actual font bytes and FT objects. Each
distinct FontFace owns distinct bytes, so resource-instance cache identities cannot
alias different axes. Typelior independently compares actual variable PDF output
to production RGB. This does not establish all variable/color-font formats.

## Shared fallback ink and PDF

cairo_face enables CAIRO_FT_SYNTHESIZE_BOLD when the immutable face requests it.
font_matrix applies size and the same explicit 12-degree oblique shear in paint
and ink_bounds. Do not enable CAIRO_FT_SYNTHESIZE_OBLIQUE: probing the existing
Cairo PDF subset path revealed reversed italic outlines. Explicit font matrices
keep the same slant in screen and embedded-font PDF; HarfBuzz already knows it for
shaping. Cairo supplies embedded synthesized subsets where necessary, retaining
show_text_glyphs/ToUnicode rather than exporting text as unsearchable paths.
Cache identity remains the owning FontFace byte allocation, distinct for synthetic
instances. Independent raster checks now enforce <1/255 mean error for fallback
fixtures and inspect the PDF text shear, so a global white-page tolerance cannot
hide a reversed italic result. No exact Word geometry is claimed.

## Character appearance, SDK 0.4

placed_glyphs includes canonical script shifts. All line highlights precede ink
to preserve neighboring overhang. Glyph/decoration source uses explicit RGB or
automatic palette ink. Shared decoration rectangles use exact font metrics. RGB
and PDF share geometry; ink_bounds unions glyphs/decorations/highlights, including
whitespace fills, for targeted repaint. Selection suppresses authored ink/fills
while preserving decoration geometry and contrasted ink.

## Font tab and effect delivery (2026-12-01)

Decoration records share physical geometry between vector painting and ink bounds. Font
metrics position continuous/double/heavy, Unicode-word-only, dotted/dashed/dash-dot and
wave underlines; explicit underline ink differs from text ink. Wave stroke bounds are
padded. Shadow/opposing relief use offset glyph paths, outline uses background fill plus
vector contour; the authored text is emitted only once. Selection override suppresses
authored paint effects. Shadow/relief/contour extents expand damage bounds. Cairo
handles PDF ActualText when one glyph has multiple original Unicode mappings.

## Screen sampling (2026-12-02)

font_options distinguishes image targets from PDF/recording surfaces: screen modes use light outline hinting, metrics remain off, and the per-instance mode selects hinted gray or explicit RGB/BGR LCD order. Default portable grayscale keeps unhinted design outlines. Retained FreeType faces permit hinting; opaque RGB24 avoids Cairo falling back to gray on transparent ARGB. PDF and ink_bounds remain unhinted and consume unchanged positioned glyphs. Automatic palette ink is black, authored colors unchanged.

## Book typography, SDK 0.6

font_matrix scales the horizontal outline and synthetic italic shear by the stored RunProperties percentage. Glyph origins are already scaled by shaping; the renderer never scales them again or reflows. Ink bounds, native RGB and embedded-font PDF share this matrix.

See [complete contract](../docs/BOOK-TYPOGRAPHY.md).

## Paragraph/architecture increment (2026-12-02)

paint intersects exact line boxes with the current vertical clip before raster/PDF text/effects. ink_bounds clips conservative bands/glyph effects to the same box. Cached geometry remains the renderer authority.

## Row heights (2026-12-04)

Both raster/PDF clip line paint to final cell/ancestor bounds. Nested borders are clipped independently when an ancestor restricts them; unmodified grid paths retain their existing shared stroke. ink_bounds intersects the same vertical clip, so hidden text has no paint damage. Canonical text is never truncated.


## Table appearance extension

Shared logical-grid border overrides and cell-owned shading are validated and remapped through structural edits. Completed layout resolves presets and visible segments; Cairo consumes that same geometry for screen/PDF. See docs/TABLE-APPEARANCE.md for bounds, inheritance, merge/split and verification contracts.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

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

## Owned note stories (2026-12-10)

paint receives the exact immutable DocumentState alongside each retained page.
It applies cell rectangle clipping only to StoryKind::table_cell; an endnote is a
separate paragraph flow, not an implicit cell. Generated reference/prefix runs keep
their actual shaped text for PDF text clusters/ToUnicode and their retained glyph
positions for raster output. Default separator rules reuse border paint. No font
substitution, reflow or source mutation is introduced.


## Default headers and inline pictures (SDK 0.33)

One weak-key cache converts immutable RGBA to Cairo-owned premultiplied ARGB surfaces. Raster/PDF share those surfaces and the line baseline/extent; no screen resampling enters canonical data. Image x positions participate in normal translation and clipping.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Physical horizontal frame clips are applied alongside vertical/cell clips before shared painting. Retained mathematical rules use effective ink color and baseline coordinates, on both raster and PDF backends. Renderer performs no layout, field evaluation or formula source conversion.


## Final memo integration

Mathematical rule rectangles participate in ink_bounds as well as paint, so source edits invalidate old overbars even when glyph extents alone do not cover the rule.


## Additional compatibility boundaries

Selected/overridden raster palettes replace mathematical rule ink as well as glyph ink; authored formula color cannot leak into a forced contrast selection palette.


## Book compatibility increment (Windows profile qualified)

Shared Cairo painting handles authored frame fill/outline and image-center rotation. Rectangle paths are explicitly cleared between frames because Cairo save/restore does not save the path. Screen/PDF use identical retained input.


## Scientific document increment (SDK 0.38)

A retained InlineImage without pixels is an offline linked-image placeholder: draw a neutral physical rectangle using the same geometry in raster and PDF. Never dereference null pixels, fetch a URI or invent image content. Normal decoded-image drawing is unchanged.


## Large-document increment (SDK 0.40)

Solid paragraph bands paint before line ink using the same page/rotation/ancestor clips as glyphs. ink_bounds includes the background rectangle so a fill-only edit damages its full old/new band. Selection overrides do not replace canonical background data.

## Repeated shared images in PDF (SDK 0.40)

Local Cairo 1.18.6 source and independent PDF inspection show that repeated uses of one image surface append the same XObject dictionary key within a page. PDF painting assigns each same-page occurrence a distinct Cairo image-surface view. Views share the one converted ARGB32 allocation through retained surface user data, so resource names differ without cloning pixels. The same occurrence views are reused across pages and repeated exports; raster tiles keep the ordinary single conversion. The renderer remains single-owner/thread as before. Synthetic same-page pictures check dictionary-key uniqueness twice; private PDF inspection counts all placements independently. No Cairo fork, binary patch or PDF byte rewriting is introduced.


## Visible tile work (SDK 0.41, qualified Windows profile)

Raster painting queries the actual Cairo clip and skips lines whose conservative
ink bounds cannot intersect it, with a two-device-pixel antialias margin. The
renderer retains an LRU of immutable page line vectors and measured bounds;
accounted retained payload is limited to 8 MiB. Oversized pages use transient
scratch storage instead. The strong copy-on-write value prevents a later mutable
client from silently invalidating cached bounds. Fonts are already retained by
the renderer; image backing is conservatively counted per placement.

Bounds include rotated pictures/placeholders, glyph overhang, decorations,
paragraph bands and mathematical rules. The same geometry drives invalidation.
PDF export uses the full vector painting path and no tile culling. Qualification
compares clipped raster output and independent cold layout; measurements exclude
physical keyboard/compositor time.


Successive page revisions reuse the most recent page's line bounds only when all
physical glyph/font, decoration, image, rule, rotation, background-band and clip
inputs compare equal. Logical source/caret offsets do not affect those bounds.
Changed inputs use fresh Cairo measurement. This removes whole-page outline
remeasurement during local typing without weakening clip conservatism or adding
a global cache. Narrow-strip tests compare the retained renderer with an
independent new renderer after source-only and physical ink changes.


LineBox run, caret and cluster vectors also use immutable shared values with
mutable detachment. Replacing one page line therefore shares the other lines'
shaped glyph payloads instead of deep-copying them. This is derived layout state;
canonical UTF-8, source offsets and serialized formats are unchanged. Static
consumers must rebuild for the SDK 0.41 ABI. Existing vector borrow rules apply.
