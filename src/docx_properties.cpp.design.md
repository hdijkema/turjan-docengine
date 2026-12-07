# docx_properties.cpp

## Responsibility

WordprocessingML formatting mappings. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

read_character/read_layout convert declared properties to canonical patches. apply_layout/layout_patch and difference retain optional values and effective run formatting. Writers emit schema-ordered run/paragraph properties, including explicit inherited tab clearing. `rStyle` is no longer reported here: Reader::run_format (docx_document.cpp) flattens the character style before direct properties. A theme-relative ink color is information because the explicit `w:val` RGB is used.

## API, ownership and failure behavior

Units remain twips internally; half-point/range/unsupported mismatches are reported. RGB is explicit or automatic. Language/proofing metadata is informational. Script-specific fonts, theme colors and arbitrary tabs are outside the first interchange profile.

## Relationships and qualification

Reader paragraph/style resolution, Writer paragraphs/styles, shared table color helpers. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.
