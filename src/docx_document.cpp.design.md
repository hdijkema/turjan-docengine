# docx_document.cpp

## Responsibility

Document, paragraph, styles and bookmark conversion. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

import_docx resolves main/styles/theme parts, reads defaults/styles/page/story order, closes bookmarks and validates a private checkpoint through Document construction. export_docx serializes the body/styles/OPC graph without editing source. Reader/Writer recurse stories through table conversion.

## API, ownership and failure behavior

Paragraph-style on/off overrides follow the Word reference capture. Style IDs/keys are fresh and Word may localize them. Resolved direct layout groups are marked direct so restoration and subsequent style edits preserve cache consistency. Empty cell tails required by Word are explicit informational normalization. Character styles have no canonical counterpart: `Reader::character_style` flattens a run's style and its `basedOn` chain (at most 16 levels, a longer or cyclic chain throws) on top of the paragraph's resolved formatting, `Reader::run_format` applies direct properties after it, and the lost link is information. Paragraph marks of empty paragraphs use the same path. `first_id` starts the private identity counter at a host frontier (`Reader::first`/`fixed_root`), so the checkpoint never collides with identities of the live document it will replace.

## Relationships and qualification

Public docx.h; package/property/table helpers; canonical Document validation. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.
