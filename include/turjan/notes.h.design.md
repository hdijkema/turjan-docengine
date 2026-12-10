# Note policy and derived reference API

The public core-only API validates document-wide NoteSettings, resolves exact
managed source-slot hits and returns owned NoteLabel values. Labels carry a note
ID/kind/source position, status, numeric value, UTF-8 decimal/Roman text and the
resolved source reference CharacterStyle. Borrowed note_reference_at pointers live
with their immutable DocumentState; label vectors own all values.

NoteLayout is a caller-qualified primary-reference page context tied to exactly one
revision. Unknown/duplicate IDs, invalid pages/count and stale revisions reject.
Incomplete contexts leave all each-page labels of that kind unresolved, avoiding
speculative later counters. Body/nested-table source order owns independent foot/
end counters; each_section currently means the single canonical section. Managed
notes outside the body traversal are explicitly unsupported_story, not omitted.
Legacy zero-width attachments are not numbered by this inline profile.

This API changes no text, IDs, Undo or layout caches. It supplies no fonts, GUI,
I/O or pagination. Positive 1..65535 starts and decimal/lowerRoman/upperRoman are
the bounded first profile. Other formats, custom marks, multiple sections and
complete note rendering/import remain roadmap gates.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

note_navigation_target resolves either reference side to the first owned note paragraph, and note text back to its parent reference. Ordinary/literal text returns nullopt; outside offsets throw. It owns returned positions only, with no GUI/layout dependence. Hosts select/reveal using current geometry.
