# docx.h

## Responsibility

Public, optional DOCX API. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

Two pure conversion entry points, owned byte/checkpoint results and structured information/unsupported reports. DocxUnsupported retains coverage details; DocxCancelled distinguishes cancellation from invalid input.

## API, ownership and failure behavior

Callers retain borrowed input bytes during the call, pass immutable snapshots and own destination/atomic-save policy. Strict default rejects unsupported functional features; explicit opt-in permits reported omissions. No live document or filesystem mutation. `DocxOptions::first_id` (import only) moves the identity range above a live document's frontier so the result can feed `Edit::replace_document`; invalid values (1 or near the 64-bit limit) throw `invalid_argument`.

## Relationships and qualification

src/docx_internal.h, src/docx_package.cpp, src/docx_document.cpp. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.
