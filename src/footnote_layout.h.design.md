# Job-local footnote allocation contract

FootnoteFlow owns measured FootnoteText glyph lines and one page queue for one
layout_document call. It borrows the immutable NoteFlow for the duration of that
call; no pointer escapes, shared cache, editor buffer or persisted counter exists.
FootnoteLine stores story-local before/after spacing. Suffix heights and paragraph
ends support constant-time remaining/group cost queries. FootnoteCursor identifies
an original note and its next unplaced line. FootnotePage copies cursors, fresh IDs
and reserved/minimum heights, never glyph arrays.

The caller measures through paragraph_lines, then trials each indivisible main
text unit with add. A failed trial must be discarded; accept commits a successful
trial and marks references seen. bottom is the main-flow limit for that allocation.
finish appends note lines and a default separator to the retained page, advances
cursors and clears its allocation. It is called exactly once per output page.
pending/spills distinguish carried text from a wholly reserved short note.

Cancellation throws LayoutCancelled. Impossible line/reference geometry throws
invalid_argument before a result is published; the source snapshot is unchanged.
Feasible short notes start with their references. Physically impossible co-located
starts relax later starts while preserving note order. Page counters, note tables,
custom separators and explicit note page breaks remain outside this profile.
Installed geometry/PDF and serial native two-view tests live in Typelior.


## Header-aware body budget

The job receives the final measured body_top after default-header layout. Footer trials and continuations therefore reserve only the actual remaining body, rather than assuming the authored top margin is still available. No header source enters footnote numbering or queues.


## Final memo integration

begin_page updates capacity after finish when a first/default header reserves a different top. Pending note cursors survive. Calling before the preceding page has finished is a logic error.
