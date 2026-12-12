# page_stories.h design

Private layout boundary shared by body flow and final page-story composition.
paragraph_lines exposes the existing shaper/line breaker internally, without
promoting font/GUI policy to the public engine API. All source references borrow
one immutable layout snapshot; issue vectors and line vectors belong to the job.

FloatingPlacement records the physical page and paragraph top chosen by body
pagination. It never becomes stored document state. header_story_lines supplies
body reservation and actual header occurrences through identical paragraph geometry.
append_page_stories consumes final page/section/placement data and adds repeating
headers, bottom-anchored footer paragraphs, text-frame clips and floating pictures.
Only the NoteFlow display cache changes when PAGE/NUMPAGES are projected.

Exceptions/cancellation abort the unpublished layout. The application cannot access
these headers through the installed API. See book and memo layout/native regressions.


## Structured-report compatibility (implementation in qualification)

Header reservation accepts the concrete optional section header distance. All section pointers and derived placement remain borrowed within one immutable layout job.


## Scientific document increment (SDK 0.38)

ParagraphWrap is private job-local flow data: actual starting top, absolute square exclusions and original first-byte continuation. paragraph_lines accepts it optionally; ordinary body/cell/page-part callers keep the same default path. A continuation reshapes from its canonical offset instead of copying a previous page width.
