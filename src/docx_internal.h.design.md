# docx_internal.h

## Responsibility

Private conversion state and shared helpers. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

Context owns cancellation/report/theme resolution. Reader owns ZIP parts, XML lifetimes, unpublished DocumentState, fresh identity frontier, style/bookmark maps. Writer borrows a snapshot and owns generated XML/report state.

## API, ownership and failure behavior

XML handles remain inside Reader-owned documents; published data consists only of values. No shared mutable globals, document worker or GUI resources. IDs are allocated from 2, reserving first body paragraph 1.

## Relationships and qualification

docx_package.cpp, docx_properties.cpp, docx_document.cpp, docx_tables.cpp. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.
