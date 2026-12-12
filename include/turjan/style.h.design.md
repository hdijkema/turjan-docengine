# style.h: authored style and physical dimensions

This headless public header is included by document.h and installed with the core.
It defines values only; no FLTK pixels, font handles, file paths or services enter
the document snapshot. Twips are signed 32-bit 1/1440-inch units. Font size uses
the same unit (20 twips/point); actual face resolution belongs to optional layout.

CharacterStyle holds family/size/bold/italic. ParagraphLayout holds alignment,
spacing, indents, increasing positive left tabs and page-break-before. ParagraphStyle
combines these as paragraph defaults with a display name and separate group
origins. Named values are copied, without cascading inheritance or per-property
provenance. Sparse CharacterSpan overrides provide resolved mixed text formatting;
optional layout performs explicit font/fallback resolution. Default family is a
request, not a guarantee of installation. PageSetup defaults to rounded A4 with
one-inch margins and a positive body. Multiple sections are not implemented.

Edit setters validate before changing drafts; immutable snapshots own copied values.
Split copies both style groups; join retains the first paragraph's style; append
starts with defaults. Equal-value setters do not publish a revision. Plain structs
can hold invalid values until validation; published values from Document edits
must pass validate_style/validate_page. Tests are in tests/document.cpp.

## Character values and spans

CharacterSpan stores a half-open scalar-aligned byte interval and a complete resolved
family/size/B/I value. Paragraph defaults cover gaps. CharacterFormatPatch uses
optional properties: absence preserves values, including explicit false. The
separate CharacterFormatState is query-only, with absence meaning mixed. These are
font properties only; underline/color/highlight and linked style definitions remain
future work. Authored units stay twips, independent of UI pixels or font discovery.

## Managed styles, SDK 0.3

ParagraphLayoutPatch adds optional alignment, spacing, indents, left stops and page-break values for definition inheritance. Absence means inherit; explicit zero/false is authored. CharacterFormatPatch now has value equality for definition snapshots.

## Character appearance, SDK 0.4

CharacterStyle appends none/single/double underline/strike, explicit 24-bit RGB
or automatic_color text/highlight and one normal/super/sub position. Patch uses
independent optionals; query absence means mixed. Explicit none/automatic differ
from absent inheritance/keep. All fields participate in equality and validation.

## Font tab and effect delivery (2026-12-01)

CharacterStyle appends independent underline_color and
shadow/outline/emboss/engrave/small_caps/all_caps/hidden flags. Patch/state counterparts
retain optional absence versus explicit false/automatic. TextLine preserves values 0-2
and appends underline-only patterns through double_wave=17; strike accepts only 0-2.
Relief and caps alternatives reject conflicting effective states. Public structure
growth requires consistently rebuilt SDK 0.5 consumers.

## Book typography, SDK 0.6

Resolved styles, optional patches and mixed queries append scale_percent, tracking, baseline_raise, kerning policy and kerning_minimum. Explicit zero/default differs from absence. Defaults preserve old rendering. Validation and all units/bounds are specified in the book typography contract.

See [complete contract](../../docs/BOOK-TYPOGRAPHY.md).

## Paragraph/architecture increment (2026-12-02)

LineSpacing is one inherited rule/value property. Multiples use 1/240 natural lines, physical minimum/exact use twips; default preserves old geometry. Optional absence differs from explicit single. See docs/PARAGRAPH-FORMATTING.md for bounds and ownership.

## Paragraph pagination (2026-12-03)

ParagraphLayout adds keep_with_next, keep_lines and widow_control (two lines on each side of a page split when feasible). Defaults are false to preserve existing documents. Optional patch flags distinguish inherit from explicit false; equality/history include them. Cell rows remain indivisible in the current layout profile.

## DOCX heading outlines (SDK 0.21)

ParagraphLayout stores outline_level 0..8 (heading levels 1..9) or 9 (body).
ParagraphLayoutPatch keeps absence distinct from explicit 9: a derived style can
inherit a heading or deliberately become body text. Equality, validation and
named-style overlay include the property. It is semantic metadata, not a font or
page-break instruction. No outline navigator or generated TOC is implied.
DOCX w:outlineLvl and conditional host checkpoint v22 preserve this value.
This public value-layout change requires rebuilding all static consumers; writer
0.2 requires engine 0.21. Synthetic DOCX and host recovery/history tests cover it.

SDK 0.22.3 admits signed left/right ParagraphLayout and patch values, including
style inheritance. Before/after spacing stays nonnegative. Physical sides can
extend into page margins; layout validates remaining usable width. These are
already signed Twips fields, so no ABI/checkpoint member is added.

## Contextual paragraph spacing (SDK 0.23) (2026-12-09)

ParagraphLayout::contextual_spacing defaults to false. ParagraphLayoutPatch adds an optional bool: absence inherits, false cancels inherited true. Stored before/after amounts remain authored Twips; only layout derives effective gaps using adjacent style identities within one story. This public aggregate change requires all static consumers to rebuild.


## Explicit ligature policy (2026-12-09)

LigatureMode is a bounded four-bit mask: standard=1, contextual=2, historical=4, discretionary=8; combinations 0..15 are supported and zero explicitly disables optional ligatures. Sentinel font_default=16 preserves legacy shaper behavior. CharacterStyle owns a resolved mode; optional patch values inherit/keep and query absence means mixed. This differs from explicit none.


## Default headers and inline pictures (SDK 0.33)

AlignedTab adds ordered center/right stops disjoint from historical left stops. An absent named-style patch inherits; explicit empty aligned_tabs clears. This keeps imported header-style tab policy even when that header currently has no tab characters.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Paragraph/named patches retain auto_space_dn and baseline_alignment independently of their resolved defaults. This preserves Word policy through interchange/recovery; it does not claim general CJK auto-spacing typography. Left tab stop zero is admitted; aligned center/right stops retain their existing positive bounds.

## Equal-width text columns (SDK 0.37 / writer 0.19)

TextColumns belongs to PageSetup (and therefore section page setups), independently from table columns. Equal-width count 1..12, nonnegative gap and optional separator are authored values; default values retain historical single-column behavior. Existing Edit::set_page provides atomic history for column changes.


## Scientific document increment (SDK 0.38)

ParagraphLayout.suppress_auto_hyphens is retained authored policy, default false. Its optional ParagraphLayoutPatch counterpart preserves inheritance and explicit false; automatic dictionary hyphenation is not implemented by this increment.


## Large-document increment (SDK 0.40)

Optional auto_before/auto_after retain explicit false versus inherited automatic spacing. Resolved solid background is automatic/no fill or RGB. These are authored paragraph properties, separate from character highlighting and derived line paint.
