# Paragraph line spacing, SDK 0.7

LineSpacing is one canonical inherited rule/value property. Its mode and amount
change together, avoiding an inherited amount being reinterpreted in another unit.

| Rule | Value unit | Result |
| --- | --- | --- |
| multiple | 1/240 natural lines | 240 single, 360 one-and-a-half, 480 double; arbitrary positive multiples |
| at_least | Twips (1/20 pt) | Greater of natural line height and authored minimum |
| exact | Twips (1/20 pt) | Authored line height, with vertical clipping |

The value range is 1..32760. Invalid values/enums reject before document publication.
Default multiple/240 preserves the prior natural metrics without an extra floating
calculation. NamedStyle::layout.line_spacing is optional: absent inherits, while
explicit LineSpacing{} overrides a base with single spacing. Direct paragraph
provenance remains group-scoped. Mixed host queries and clear/split/history retain
the same canonical value; no field stores a UI dropdown index, centimeter or pixel.

```cpp
auto style = turjan::find_paragraph(edit.state(), paragraph).style;
style.layout.line_spacing = {turjan::LineSpacingRule::exact, 290}; // 14.5 pt.
edit.set_style(paragraph, style);
```

ParagraphInput::line measures natural ascent/descent/gap from retained exact fonts,
including character sizes and baseline shifts. Extra leading is split around the
natural box; a smaller exact box is bottom-aligned. LineBox retains the chosen
height/baseline and clip_to_line. Body pagination and table row measurement consume
those same boxes, as do hit testing and selection rectangles.

PageRenderer clips exact line ink on raster and PDF paths and clips conservative
ink bounds to that vertical band. The widget compares clip_to_line when deciding
whether cached line pixels can be retained, including the case where exact height
equals natural height and glyph positions do not otherwise change. Multiples below
one may overlap ink; only exact mode requests clipping. Natural font metrics and
the initial leading policy are explicit engine behavior, not verified Word metrics.

Typelior converts cm/points once at the edit boundary and resolves private previews
through this same engine. The atomic optional value participates in inherited
definitions, mixed selection, existing paragraph split/history and conditional host
checkpoint v8. Legacy-only documents retain exact v1-v7 writing/readback. Older
applications reject v8; SQLite schema/transactions/retention remain unchanged.
Rebuild static consumers against SDK 0.7 because public structures grew.

Tests use real pinned fonts, direct/mixed/inherited values, invalid atomic rejection,
split/history, exact checkpoint/SQLite reopening, six produced PDFs and independent
Poppler word coordinates/raster output. Native viewport tests change only clipping
at the same line geometry, then undo and compare actual cached pixels. Word reference
capture, keep-with-next/keep-lines/widow policy, contextual spacing, mirrored indents,
outline navigation, advanced tab stops and large-book performance remain separate work.

The authored unit distinction and exact-height positioning are informed by
[Microsoft's OOXML line-spacing reference](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.wordprocessing.spacingbetweenlines.line).
That reference is not proof of runtime Word equivalence. See
[host architecture](../../FLTK/typelior/docs/ARCHITECTURE.md) and
[ADR-060](../../FLTK/fltk-writer/docs/adr/060-canonical-line-spacing.md).

## Paragraph pagination (2026-12-03)

SDK 0.8 adds real keep-with-next, keep-lines and two-line widow/orphan rules, shared canonical page geometry, optional inherited flags and conditional host v9 recovery. See [policy, API and limits](PARAGRAPH-PAGINATION.md). Word comparison and large-book/incremental qualification remain open.

Signed physical paragraph side indents are admitted in SDK 0.22.3. A left value
-142 twips starts 142 twips inside the left margin; right -284 enlarges the usable
width by 284 twips. First-line offsets add independently. Native property dialogs
can author signed sides while ordinary spacing stays nonnegative. Shared layout
and existing signed checkpoint fields retain these values; no screen-only layout
workaround or new paragraph model is introduced.

## Contextual spacing (SDK 0.23)

Same-style spacing now has one canonical boolean with optional definition inheritance. A pure private helper derives effective gaps within each story; all body/table/rotation/keep paths consume it. One-sided contributions use the ISO maximum-minus-contributions rule with a zero floor. Other boundaries retain the basic additive spacing profile. Stored values, immutable source and history never change during layout. See src/paragraph_spacing.h.design.md and shared ADR 099 for exact scope.
