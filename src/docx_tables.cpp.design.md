# docx_tables.cpp

## Responsibility

Canonical table and Word grid conversion. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

Reader reconstructs unique owners from gridSpan/vMerge and imports nested cell stories. Direct physical border segments override table defaults and conflicts report. Writer emits owners once, empty merge continuation cells, row/header properties and physical grid preferences.

## API, ownership and failure behavior

Fixed-grid interchange is bounded to 4096 logical cells, 64 columns and 16 nested tables; merged grids use existing canonical bounds. Floats, negative indents, conditional style content and independent row alignment reject by default. Word autofit is information: the saved `tblGrid` is the last computed result, which the fixed-grid model keeps, so only later content-based resizing is lost. Theme-relative border colors and shading use their explicit RGB fallback, also as information. Localized basic table styles are resolved through definitions, not only style IDs. Word ignores left indent for non-left alignment; export reports that combination.

## Relationships and qualification

docx_document.cpp story recursion, property/color helpers, structure.h validated grid model. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.

## D2 correctness increment (SDK 0.20.2)

Saved autofit grids always retain explicit widths, including equal columns and nested tables. Only a fixed-layout, automatic-width table whose equal columns exactly fill the available parent extent uses the canonical automatic shorthand. A narrow fixed table also retains its saved widths. Theme ink/fill fallbacks use the same helper as ordinary text, including patterned foreground colors.

## Modern percent-width basis (SDK 0.20.3)

Export uses the same private table_width_budget as layout. Indentation does not
reduce the relative basis; cell padding is internal. Integral grid widths retain
the existing proportional rounding. Imports of relative tables in mode 12/14,
missing/default mode or an unrecognized mode report table-percent-compatibility
as unsupported. Only mode 15 follows this qualified measurement profile. Strict
import refuses that reported difference; explicit partial import retains the
report and exports a modern-mode file. Frozen autofit does not erase this gate.
Word outer-border width/origin deltas remain recorded, not silently calibrated.

## Incomplete source grids (0.21)

A legal Word row can omit leading/trailing grid positions. The canonical table
currently requires complete ownership. A row whose consumed columns differ from
the grid reports sparse-table-row and throws DocxUnsupported, including in partial
mode. Do not fabricate cells or classify every such file as corrupt. Invalid
span/merge topology still fails validation. Synthetic package/mutation tests and
the explicitly supplied local corpus distinguish these outcomes.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Resolve unconditional custom table style chains for run appearance, cell margins and shared borders before direct table overrides. Cell paragraph styles override the table character base normally. Unsupported conditional/tcPr semantics remain diagnosed; this is not blanket custom-table-style admission.


## Structured-report compatibility (implementation in qualification)

Count control-wrapped cells exactly once, preserving their cell Story metadata. Materialize supported table-condition fonts/fills/padding/edges before direct cell/run overrides. Real omitted-grid cells still reject. Conditional styles normalize to direct appearance rather than pretending to remain live named table styles.

## Numeric margin-relative floating tables
Read/write real `w:tblpPr` with `horzAnchor=margin`, `vertAnchor=margin`, numeric tblpX/Y and four text distances. Export `tblOverlap=never`. Unsupported symbolic/page/text/nested anchoring reports an explicit import issue; the engine's graph/layout admission still applies. Geometry is not rewritten into DrawingML text boxes. Ordinary table XML is unchanged when placement is absent.

Retain the existing floating-table diagnostic category for unsupported anchor profiles. Numeric coordinates/distances outside the canonical nonnegative bound also report that category: strict import rejects, while explicit allow_unsupported may omit placement with a report and retain a real in-flow table. Invalid XML/numeric syntax remains an error. Independent Python ZIP/XML inputs qualify this boundary and verify tblpPr output directly.
