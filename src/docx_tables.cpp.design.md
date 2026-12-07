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
