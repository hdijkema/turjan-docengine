# style.cpp: validation at the document command boundary

validate_style rejects empty style/font names, nonpositive size, negative before/after
spacing, invalid enum values and nonpositive/duplicate/unordered tabs.
Signed side and hanging first-line indents are allowed. Names are labels; installed font lookup
and Unicode/name normalization are not part of this module.

validate_page rejects nonpositive dimensions, negative margins and a nonpositive
body. Sums use int64_t so hostile int32_t values cannot overflow validation.
Both functions are stateless, throw invalid_argument, and leave inputs unchanged.
Document's Edit calls them before replacing copied paragraph/page data. They do
not paginate, allocate fonts, inspect files or enforce a typographic profile.

Document tests verify invalid tabs/overflowing margins, snapshot independence,
equal-value no-ops, split propagation and formatting undo/redo. This is an initial
input contract, not full OOXML style validation.

## Character appearance, SDK 0.4

Validate every decoration/script enum and accept only RGB <= 0xffffff or the
automatic_color sentinel. Invalid values reject before publication, including
checkpoint restore and inherited definition resolution.

## Font tab and effect delivery (2026-12-01)

Validate all underline patterns, 24-bit/automatic underline color, restricted strike
patterns and conflicting emboss/engrave or small/all caps. Validation remains pure and
font-independent; failed command/import publishes nothing.

## Book typography, SDK 0.6

Validation rejects scale outside 1..1000%, tracking beyond +/-4000 twips, raise beyond +/-31680 twips, invalid kerning policy and threshold outside 0..32760 twips before publication. Defaults preserve the earlier style contract.

See [complete contract](../docs/BOOK-TYPOGRAPHY.md).

## Paragraph/architecture increment (2026-12-02)

validate_style rejects unknown line-spacing rules and values outside 1..32760 before publication. This does not resolve fonts or impose GUI units.

## DOCX heading outlines (SDK 0.21)

ParagraphLayout stores outline_level 0..8 (heading levels 1..9) or 9 (body).
ParagraphLayoutPatch keeps absence distinct from explicit 9: a derived style can
inherit a heading or deliberately become body text. Equality, validation and
named-style overlay include the property. It is semantic metadata, not a font or
page-break instruction. No outline navigator or generated TOC is implied.
DOCX w:outlineLvl and conditional host checkpoint v22 preserve this value.
This public value-layout change requires rebuilding all static consumers; writer
0.2 requires engine 0.21. Synthetic DOCX and host recovery/history tests cover it.

## Signed paragraph sides (SDK 0.22.3)

Physical left/right paragraph indents now accept signed Twips, like first-line
indents. Before/after spacing remains nonnegative. Page margins and table indents
keep their separate existing validation. Layout still rejects an unusable line
width; origin/available-width arithmetic already widens into double before adding
side/first-line values. No new field or checkpoint representation is introduced;
older engines can reject negative values they did not admit.


## Explicit ligature policy (2026-12-09)

Canonical validation rejects ligature values above font_default=16. Values 0..15 intentionally represent any combination of the four declared category bits; none is valid and different from absence/default.


## Default headers and inline pictures (SDK 0.33)

Validation checks positive ordered center/right stops, valid alignment enum and no positions shared with ordinary left tabs.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Custom left tab stop zero is a valid authored position; strict ordering and negative-position rejection remain. Center/right aligned tabs retain their prior positive/nonconflicting contract.

## Equal-width text columns (SDK 0.37 / writer 0.19)

validate_page widens text-column gap arithmetic and rejects zero/excessive counts, negative gaps or no remaining text width before publishing a draft. It does not resolve fonts or impose a screen-dependent minimum width.


## Large-document increment (SDK 0.40)

Paragraph backgrounds are validated as automatic or 24-bit RGB at the normal publication boundary. Existing spacing, font and flow constraints remain unchanged.
