# Derived footnote/endnote flow inputs

NoteFlow is job-local input to the existing paragraph/table layout chain. It borrows
one immutable DocumentState and owns source-order block/owner/spacing arrays plus
reference/prefix labels. No canonical story, source text, paragraph ID or history is
changed. The context lives for the full synchronous layout/intrinsic measurement.

Construction admits managed LTR footnotes/endnotes with resolved counters and paragraph-only
note stories. Other objects, legacy attachments, page-dependent counters,
secondary/hidden references and note tables reject explicitly. Actual bidi analysis
is checked in ParagraphInput. Independent Word separators/custom body-marker runs
remain a later DOCX/model gate.

Endnote blocks append to the body flow. Footnote labels remain a separate source-
order vector for FootnoteFlow page reservation; both share reference/prefix maps.
