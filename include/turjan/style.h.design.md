# style.h: authored style and physical dimensions

This headless public header is included by document.h and installed with the core.
It defines values only; no FLTK pixels, font handles, file paths or services enter
the document snapshot. Twips are signed 32-bit 1/1440-inch units. Font size uses
the same unit (20 twips/point); actual face resolution belongs to future layout.

CharacterStyle holds family/size/bold/italic. ParagraphLayout holds alignment,
spacing, indents, increasing positive left tabs and page-break-before. ParagraphStyle
combines these with a display name and separate group origins. This is resolved
whole-paragraph formatting: named values are copied, without cascading inheritance,
per-property provenance, styled runs or font-fallback claims. Default family is a
request, not a guarantee of installation. PageSetup defaults to rounded A4 with
one-inch margins and a positive body. Multiple sections are not implemented.

Edit setters validate before changing drafts; immutable snapshots own copied values.
Split copies both style groups; join retains the first paragraph's style; append
starts with defaults. Equal-value setters do not publish a revision. Plain structs
can hold invalid values until validation; published values from Document edits
must pass validate_style/validate_page. Tests are in tests/document.cpp.
