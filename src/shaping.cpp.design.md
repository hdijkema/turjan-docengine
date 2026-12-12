# HarfBuzz adapter implementation

FontFaceData stores copied bytes, an HB blob borrowing those bytes, an immutable HB
face, face index and UPEM. Member destruction order releases face/blob before bytes.
The constructor rejects empty/oversized input, invalid face index and missing glyph
tables/units. The public class holds shared_ptr<const FontFaceData> to permit real
immutable sharing between workers without exposing HB types in public headers.

shape_run first gets validated UTF-8 grapheme boundaries from core, validates its
explicit script/direction/language/size and rejects paragraph LF/TAB. A call-local
HB font uses native OpenType design metrics; a call-local buffer carries directed
UTF-8 and monotone grapheme clusters. hb_shape produces the only canonical glyphs;
design-unit positions/extents scale to authored twips, independent of display DPI.

HarfBuzz allocation failures and absent font metrics fail before returning a
partial result. Glyph zero is retained and its unique logical cluster reported;
there is no silent system-font fallback. Each result owns text, arrays and a copy
of the shared immutable FontFace. Cluster indices remain logical original bytes
even when RTL output is visually ordered. Grapheme boundaries are separate and
cannot be replaced by glyph indices or assumed ligature caret positions.

Typelior's installed shaping consumer tests exact pinned kerning, combining
retention, RTL cluster order, missing glyphs, physical scale and concurrent calls
with shared immutable font bytes. No paragraph bidi, fallback, line/page layout,
viewport, export or complete-script qualification is implied by these small cases.

The adapter retrieves native GDEF caret positions in horizontal design space and
scales them with the glyph metrics. Layout later adjusts for glyph placement and
validates their count/order/extent before treating them as exact internal carets.

## Retained fvar values

FontFaceData owns validated design coordinates. Construction checks finite values,
HarfBuzz axis existence/range and duplicate tags before publishing immutable state.
shape_run creates its own mutable hb_font and applies these values before metrics
and shaping. Default construction retains the earlier behavior. Exact coordinates
travel with ShapedRun.face to render.cpp; no system font lookup is introduced.

## Synthetic metrics

FontFaceData retains FontSynthesis. shape_run sets HarfBuzz synthetic bold using
0x0AAA/65536 em horizontally/vertically and non-in-place advance adjustment; these
are the pinned FreeType emboldening defaults. Synthetic italic sets slant to
0x0366A/65536 (about 12 degrees). Worker-local HB fonts receive effects after scale/
variation setup, before metrics/shaping. No alternate text or synthetic Unicode is
authored. The requested family and B/I are already stored by the existing model.
Real-face inputs have no effects and remain unchanged. Actual fallback metrics,
embedded text and output are qualified in Typelior, not duplicated in core tests.

## Character appearance, SDK 0.4

Read HarfBuzz OpenType underline/strike metrics from the same exact font instance
after shaping. Missing values use em-relative fallbacks; thickness stays positive
and at least one twip. Metrics travel with retained glyph/font inputs.

## Font tab and effect delivery (2026-12-01)

Uppercase display input is decoded with the existing utf8proc dependency. hb_buffer_add
receives mapped Unicode scalars with original byte cluster IDs; Unicode content type and
monotone grapheme clustering are explicit. ShapedRun retains authored text for geometry
and Cairo Unicode mapping. No text replacement or OS font lookup is introduced.

## Book typography, SDK 0.6

shape_run keeps HB native OT shaping, with explicit kern only when requested. Nonzero tracking disables optional ligatures, then scales x geometry/GDEF carets and adds distance at visual cluster boundaries. Required shaping/marks remain. Negative tracking clamps cluster progress at zero; vertical metrics remain unscaled.

See [complete contract](../docs/BOOK-TYPOGRAPHY.md).


## Explicit ligature policy (2026-12-09)

Explicit masks set the liga/clig/hlig/dlig OpenType flags independently. font_default supplies no override, preserving older behavior. Existing nonzero tracking subsequently disables optional ligatures so letters remain independently spaced. rlig, mark, ccmp and contextual-alternate calt are not disabled by this policy. HarfBuzz retains original text/cluster associations and font-dependent fallback.


## Large-document increment (SDK 0.40)

FontFaceData owns one configured immutable HarfBuzz font in addition to its immutable face/blob. Variation coordinates, UPEM scale and synthetic effects are set once; every shape_run owns only its mutable buffer/features/output. Concurrent readers never modify font scale or settings. Exact cold glyph output and concurrent/session tests guard this optimization.
