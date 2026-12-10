# Note numbering and effective reference projection

validate_note_settings checks enum domains, positive Word unsignedShort starts and
placement. Edit::set_note_settings validates before assignment and preserves no-op
history. note_reference_at resolves only marked note objects through their exclusive
bookmark, never treating a literal U+FFFC as ownership.

note_labels builds local anchor/paragraph maps, sorts references by source byte
position and traverses body blocks plus nested table cells. Independent foot/end
counts produce decimal or subtractive Roman strings. Layout-dependent each-page
counts use separate maps per physical reference page and kind. Missing any managed
occurrence conservatively leaves that kind's page-based values unresolved. A stale
context throws RevisionConflict before values can be mistaken for current output.
Secondary-story notes receive unsupported_story. All state remains immutable and
all returned values own their strings/styles; there is no mutable counter cache.

Reference appearance comes from ordinary canonical character spans at the source
slot. Positive Roman values use repeated M above 3999; this is a deterministic core
profile, not new live Word qualification. Single-section restarts retain authored
intent without claiming multi-section layout. Existing registry lookups/validation
costs remain unqualified at large-document scale. Host model and installed consumer
probes own feature verification.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

set_note_marker validates before assignment, reuses history and skips equal values. note_navigation_target follows canonical ownership, accepting either reference atom side and any paragraph in that note. No source text, view state or persistent cache changes.

Marker-only font names also pass the existing canonical UTF-8/NUL/CR validator. Invalid names reject both atomic marker edits and untrusted recovered structure; the published snapshot stays unchanged.


## Default headers and inline pictures (SDK 0.33)

Note queries/labels explicitly exclude image atoms. Shared U+FFFC ownership does not confer note semantics, navigation or numbering; note-marker edits reject images.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Note-only operations select exact footnote/endnote kinds; managed image/math objects cannot accidentally enter note counters, marker formatting or navigation.
