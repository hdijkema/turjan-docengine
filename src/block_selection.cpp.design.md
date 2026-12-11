# block_selection.cpp: contiguous mixed document selection

This core-only module represents a contiguous interval of story blocks with two
independent collapsed LiveRanges. Ordinary TextRange registrations remain within
one story; there is no copied document or UI-dependent selection authority.

path validates grapheme endpoints and walks paragraph/table ancestors. span picks
the nearest common story and orders its blocks; boundary table blocks close over
their complete owned cells, while boundary paragraphs keep exact byte intervals.
select_blocks only takes over intervals containing a table. Ordinary text/cell
ranges retain their established registration. select_document explicitly covers
the main story, including tables first/last; a retained body paragraph sentinel
prevents reassociation after document replacement. Other header/note stories are
excluded from select_document. selection_story and selected_interval project current canonical scope.

replace_blocks removes selected owned tables/attachments and selected paragraph
bytes through existing Edit primitives. It joins surviving selected paragraphs,
retaining outside prefix/suffix bytes. A table-only interval inserts one paragraph
at the actual story boundary. Validation and the existing expected transaction
publish everything once; failures leave content/history unchanged. Widget readonly
policy remains in fltk-writer. Undo restores IDs, nested ownership and registered
carets in other editors. Selection metadata itself is transient and not persisted.

The host model regression covers forward/reverse cross-table ranges, intervening
paragraphs, partial character formatting/case, replacement/Delete All, table-only
boundaries, invalid UTF-8 and independent carets/history. Native tests exercise
actual Ctrl+A and mouse drag; physical platform qualification remains separate.

## Atomic inline note references (2026-12-09)

Mixed block deletion skips managed references in its preliminary object-removal
pass. Their source erase removes ownership at the original saved byte intervals;
pre-removing slots would shift those intervals twice. Legacy zero-width attachments
and fields retain their existing handling. Whole table removal owns nested notes.

Endpoint validation also uses editing_boundaries, so the common-story selection
path accepts both sides of managed atoms near combining/Prepend text. The initial
focused regression exposed the previously remaining untailored validator.


Inline fields are removed by their one selected source erase, not before saved interval offsets are consumed. Pre-removal remains only for zero-width metadata fields. Fully selected contents ranges remove their index ownership; Undo restores the original fields, tables and index. The structured fixture and native whole-document replacement tests cover this former double-erase failure.
