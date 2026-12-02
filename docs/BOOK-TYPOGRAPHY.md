# Book character typography, SDK 0.6

## Properties and public contract

`CharacterStyle`, `CharacterFormatPatch` and `CharacterFormatState` carry:

| Property | Resolved default | Authored limits and meaning |
| --- | --- | --- |
| scale_percent | 100 | Integer 1..1000%; horizontal outlines, offsets, advances and GDEF carets |
| tracking | 0 | Signed -4000..4000 twips, additional distance between shaped clusters |
| baseline_raise | 0 | Signed -31680..31680 twips; positive raises without changing nominal size |
| kerning | font_default | Preserve HarfBuzz defaults, explicitly disabled, or threshold |
| kerning_minimum | 0 | 0..32760 twips; threshold compares authored font size, including equality |

Twenty twips equal one point. Horizontal scale does not multiply authored tracking.
Script position remains independent: the manual raise is added to the existing
super/subscript shift. Automatic line metrics include the shifted outlines.
Patch absence means unchanged for direct edits and inheritance in definitions;
explicit zero/100/font_default is an authored override. Query absence means mixed.
The threshold value is retained even while its policy is inactive.

```cpp
turjan::CharacterFormatPatch format;
format.scale_percent = 95;
format.tracking = 12; // Expanded by 0.6 pt.
format.baseline_raise = 40; // Raise 2 pt.
format.kerning = turjan::KerningMode::threshold;
format.kerning_minimum = 240; // 12 pt and above.
editor.format_characters(format);
```

An existing selection publishes one reversible edit. At a caret this sets local
typing attributes; only subsequent insertion creates a document revision. Other
windows retain their own selection and typing state. Invalid properties reject
before publication. Canonical UTF-8 bytes, grapheme positions and identities are
unchanged by appearance. Rebuild every static client for the larger public structs.

## Implementation and ownership

TextEditor -> CharacterFormatPatch -> immutable Document edit -> paragraph
Item/visual Segment -> shape_run -> stored glyph/caret/line geometry -> shared
PageRenderer ink/raster/PDF. There is no FLTK or persistence dependency in core.
FontFace retains its font bytes; layout owns its resulting geometry.

HarfBuzz handles native font shaping. Nonzero tracking disables optional
liga/clig/dlig/hlig, retaining required shaping and mark/joining features. Additional
distance is applied at visual shaped-cluster boundaries, including a following
visible non-tab run on the same line. It is not inserted between base/combining
marks or required ligature pieces. The preceding visual run supplies the boundary
distance. The final visible cluster has no trailing gap; tabs and collapsed trailing
spaces retain their existing policy. Extreme condensation clamps each cluster's
total advance at zero to prevent reversed progress; the authored value is preserved.
These are explicit initial policies, not a Word-equivalence claim.

Scale transforms glyph x offsets/advances and GDEF caret positions. Cairo uses the
same horizontal outline matrix; wrapping, selection, hit testing, decoration widths
and conservative ink invalidation consume the common geometry. Positive manual
raise subtracts from the y-down baseline shift. Kerning is an explicit HB `kern`
feature only for disabled/threshold; font_default leaves shaping unchanged.

## Host integration and persistence

Typelior composes the Advanced Font page from ordinary native FLTK controls, using
the existing private draft and canonical preview for selection and style editing.
Blank values and the inherit/keep choice preserve their existing meanings. Reset
clears these private overrides; child and parent Cancel never author document state.
OpenType feature authoring is not exposed as an inert control.

Typelior conditionally selects checkpoint payload v7 for these properties, including
explicit default-valued definition patches. Old v1-v6 payloads remain readable and
legacy-only documents retain their previous byte encoding. Old applications reject
v7; do not alternate application versions on one recovery store. SQLite schema,
background checkpoint ownership, transactions and retention are unchanged.

## Qualification and remaining work

Typelior owns synthetic model, actual native-dialog, cross-window typing,
Unicode/RTL/combining-cluster, wrapping/caret, exact recovery and pinned-font output
tests. Independent Poppler rendering/extraction and PDF matrices verify produced
output rather than reimplementing shaping in a test. Original Word baseline tests
remain separate; the new typography cases have not yet been captured against Word
because a user Word instance was open during qualification.

Still open: cross-paint-boundary kerning/ligatures, configurable OpenType/variable
features, complex-script tracking policy parity, Word compatibility/line-metric
flags, DOCX mapping/roundtrip, accessibility, non-Windows and throughput qualification.
Paragraph line spacing/text-flow is the following canonical/UI package.

See [character appearance](CHARACTER-APPEARANCE.md), [API](../API.md),
[host capabilities](../../FLTK/typelior/docs/STYLE-CAPABILITIES.md) and
[ADR-058](../../FLTK/fltk-writer/docs/adr/058-book-character-typography.md).
