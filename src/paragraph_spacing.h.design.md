# Story-local contextual paragraph spacing

Private pure helper for layout.cpp. paragraph_spacings borrows a validated immutable
DocumentState and Story and returns owned before/after measurements in block order;
table entries remain zero. No pointers, widgets, source edits or persistent state
are retained. Lookup/allocation failures propagate to the calling layout job.

Only directly adjacent paragraph blocks can form a boundary. Nonzero style IDs
must match exactly; legacy unlinked paragraphs compare their style name. Direct
font/layout changes do not break a named-style identity, and sharing a base does
not equate distinct styles. Tables, nested stories and separate cells interrupt
adjacency.

When either equal-style paragraph enables contextual_spacing, the gap is
max(previous.after,current.before) minus each enabled paragraph contribution,
clamped to zero using widened arithmetic. Assign zero to the preceding effective
after and the remaining gap to the following effective before. Both flags produce
zero; one flag can leave a residual. Authored amounts never change. The untouched
basic profile retains additive before/after spacing at other boundaries; this
increment is not a global Word spacing/automatic-spacing compatibility claim.

Body pagination/keep reservations, horizontal and rotated cells, AutoFit and
fragment CellUnits consume these measurements. Model/history/DOCX tests cover
inheritance, false and source invariance; the installed contextual layout test
asserts actual gaps, row height and keep/lookahead, including the ISO one-sided
200/240-twip example. Legacy allowSpaceOfSameStyleInTable remains explicitly
unsupported rather than silently overriding this rule.

Specification: [Microsoft ISO 29500 excerpt](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.wordprocessing.contextualspacing?view=openxml-3.0.1).
