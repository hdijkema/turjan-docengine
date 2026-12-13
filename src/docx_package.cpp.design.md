# docx_package.cpp

## Responsibility

Bounded OPC ZIP and namespace layer. This is part of the optional headless `turjan::docx` component.

## Structure and internal flow

unpack checks entry names, collisions, encryption, sizes and CRC before retaining parts. related follows actual internal OPC relationships, normalizing package paths. xml parses bounded XML and rejects DTDs. pack emits sorted, time-free in-memory ZIP parts.

## API, ownership and failure behavior

No extraction, implicit file/network fetch, passwords or macros. Context deduplicates at most 256 issues and finish enforces the explicit-loss contract. Malformed/resource failures do not return a partial checkpoint. XML traversal checks are not complete OOXML XSD validation.

## Relationships and qualification

miniz, pugixml; public API and private Context. Typelior `tests/docx` exercises semantic roundtrips, independent ZIP/XML, rejected inputs and optional pinned external fixtures. Word captures are separate explicit synthetic tests. See [the interchange profile](../docs/DOCX-PROFILE.md) for supported scope and remaining limits. Windows is the qualified platform; arbitrary Word fidelity and other platforms are not claimed.

## External hyperlink resolution (2026-12-09)

external_hyperlink derives the actual source part relationship name, validates the relationships namespace, exact ID uniqueness, hyperlink role and External mode. URI targets are not OPC paths and are never normalized, extracted, fetched or launched. Missing/duplicate/wrong-role targets reject; package byte/node limits remain in the existing XML/archive boundary.


## Explicit ligature policy (2026-12-09)

known accepts the exact Word 2010 ligatures extension only when the caller lists w14:ligatures. Other extension properties, wrong namespaces and unrelated w14 elements remain unsupported; no generic local-name bypass is introduced.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

related additionally validates exact Relationship namespace/name, nonempty IDs and unique identities before resolving internal core/note targets. External core targets and missing parts reject. External note hyperlinks still use the existing opaque-URI path, without fetching.


## Default headers and inline pictures (SDK 0.33)

related optionally selects an exact relationship ID while retaining namespace, duplicate-ID, internal-target and package-bound checks. This supports several image resources without weakening unique-role core relationship checks.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Scientific document increment (SDK 0.38)

external_relationship validates part-local relationship identity, namespace, external mode and requested role without resolving the target. Existing external_hyperlink delegates to it; picture import requests image. A missing, duplicate or wrong-role edge rejects before document publication.

## Large canonical exports (SDK 0.40)

The per-part XML node cap is two million, with the existing byte, depth, DTD and package caps retained. Explicit formatting in a valid 26,496-paragraph canonical export exceeded the former million-node threshold, so it could save but fail strict reopening. Independent synthetic parser fixtures admit slightly over one million nodes and reject over two million; private native whole-document replacement/Undo additionally checks strict reopening. This is bounded admission, not unbounded parsing or XSD validation.

The reserved xml prefix resolves to the XML namespace without a declaration,
as required for ordinary xml:space. This enables namespace-aware inherited text
policy while preserving arbitrary Word prefix and default-namespace handling.
