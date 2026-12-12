# docx_properties.cpp

## Responsibility

WordprocessingML formatting mappings. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

read_character/read_layout convert declared properties to canonical patches. apply_layout/layout_patch and difference retain optional values and effective run formatting. Writers emit schema-ordered run/paragraph properties, including explicit inherited tab clearing. `rStyle` is no longer reported here: Reader::run_format (docx_document.cpp) flattens the character style before direct properties. A theme-relative ink color is information because the explicit `w:val` RGB is used.

## API, ownership and failure behavior

Units remain twips internally; half-point/range/unsupported mismatches are reported. RGB is explicit or automatic. Language/proofing metadata is informational. Script-specific fonts, theme colors and arbitrary tabs are outside the first interchange profile.

## Relationships and qualification

Reader paragraph/style resolution, Writer paragraphs/styles, shared table color helpers. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.

## D2 correctness increment (SDK 0.20.2)

Theme normalization is informational only with a real RGB fallback. The shared read_theme_color helper parses the ordinary value first and classifies unresolved automatic/missing fallback as unsupported. Underline color and run fill follow the same rule as text ink; malformed RGB remains an input error even in partial mode. The helper does not resolve theme palettes, tint or shade.

## Outline mapping (0.21)

read_layout accepts w:outlineLvl into the optional canonical patch; validation
rejects values outside 0..9. apply_layout overlays it and layout_patch exposes the
resolved value. write_layout emits it after justification, retaining paragraph
property order. Absence and explicit body level 9 remain different for styles.

Signed paragraph ind left/right and start/end aliases are retained exactly in
SDK 0.22.3, rather than clamped to zero with a loss notice. Existing physical-side
writing emits signed values; direct/named inheritance and hanging first-line
formatting remain intact. Invalid integers/overflow and negative before/after
spacing still reject. Page/table margin policies and other unsupported features
are unchanged. Independent XML and host recovery/history tests cover the values.

## Contextual DOCX mapping (2026-12-09)

read_layout reads the on/off element into the optional canonical property, including val=0. apply_layout/layout_patch and write_layout preserve direct and inherited values. This replaces the contextual-spacing unsupported notice; before/after spacing values are not rewritten. Unsupported unrelated properties retain their strict reports.


## Single-level lists (2026-12-09)

numPr is recognized here but interpreted by Reader::numbering, not as ordinary ParagraphLayout. Numbering in used styles/defaults remains an explicit style-numbering gap in Reader rather than being silently accepted.


## Explicit ligature policy (2026-12-09)

read_character maps the sixteen ST_Ligatures tokens, including Word spelling discretional, using namespace-aware node/value checks. Duplicate/missing values reject; unknown modes/attributes/children report loss. Explicit none overrides inherited categories. write_character emits w14:ligatures with root w14/mc namespaces and mc:Ignorable only when required. Legacy font_default stays absent; resetting to shaper default above an explicit policy is reported because OOXML has no such value.


## Default headers and inline pictures (SDK 0.33)

Left and center/right tab stops are parsed as ordered canonical values. clear removes either kind; export includes explicit clears against inherited stops. Layout patch/application preserves aligned stops rather than flattening them into left tabs.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Preserve Word autoSpaceDN and baseline textAlignment flags with explicit default cancellation. Numbering tabs at zero are retained and num tabs resolve to left stops. Other leader/alignment policies keep explicit diagnostics.


## Additional compatibility boundaries

Left/numbering tab stop zero is admitted; zero center/right alignment remains an explicit unsupported diagnostic rather than reaching canonical aligned-tab validation as a malformed model.


## Structured-report compatibility (implementation in qualification)

Condition flags are admitted only inside a table context and normalized with an explicit information report. A separate complex-script face on currently ASCII-only run/paragraph-mark source is informational; actual non-ASCII differing script faces remain unsupported.


## Scientific document increment (SDK 0.38)

suppressAutoHyphens is a real optional paragraph policy through read_layout, apply_layout, layout_patch and write_layout; named inheritance retains it. It is not discarded as proofing metadata. Runtime automatic hyphenation remains disabled.


## Actual Word-reference correction

Complex-script bold/italic comparison now applies the same toggle interpretation as ordinary booleans in a character-style context; matching b/bCs or i/iCs no longer produces a false unsupported distinction after toggling an inherited value.


## Large-document increment (SDK 0.40)

Read/write solid clear/nil paragraph shading and automatic-spacing OnOff attributes, including direct false overrides. Line-count spacing, patterns and unresolved theme colors remain explicit unsupported inputs. Named-style patches retain policy independently of direct spacing amounts; the native HTML default derives one em when automatic spacing is enabled.
