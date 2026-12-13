# Worker paragraph measurement contract

ParagraphCache belongs to one LayoutSession worker and fixed font/options generation. begin retains current immutable paragraph owners and removes changed/deleted entries. get returns independent line values; put retains natural, unplaced geometry and its measurement issues. The key includes owner identity, origin, width and cell options. Generated markers, fields, object-dependent atoms and float-band continuations bypass reuse. The private cached layout entrypoint uses the same complete paginator as public layout_document; it does not skip page flow. No shared mutable or persisted document state is added.


## Frozen natural measurements (SDK 0.41)

An ordinary worker publication freezes private cache lookup maps while sharing
immutable copy-on-write natural line payloads. The owner thread may read those
maps during bounded paginator restart; it never reads the mutable worker cache or
changes its counters. Exact source owner/text/style/context and font-generation
rules still apply. Changed/object-dependent paragraphs shape normally. The model
retains no cache. The existing worker payload budget remains 128 MiB; concurrently
retained old/new generations can coexist, and maps add source-proportional metadata.
No natural glyph arrays are duplicated merely by freezing a generation.

## Detached candidate reuse (2026-12-13)

admit_detached rebinds equivalent paragraph allocations only in a private
preflight cache copy, before normal begin. The live worker keeps allocation-based
retirement unchanged.
Only exact text/style/span equality preserves a replaced entry; dynamic eligibility
and origin/width/cell options still guard reuse. No map or counter is shared mutably.
