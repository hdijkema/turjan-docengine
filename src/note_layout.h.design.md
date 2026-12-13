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


## Default headers and inline pictures (SDK 0.33)

The immutable per-job flow also supplies borrowed owned-image lookup by paragraph/byte position. Note reference/prefix maps remain separate from image objects.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


Image inputs are indexed once by paragraph/byte position per immutable job. Ordinary graphemes do not scan the object/bookmark registries; special editing boundaries are requested only for paragraphs owning note/image atoms. This avoids introducing a per-character object scan in note-heavy documents.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

The fields registry is a per-layout-job owned projection, distinct from references/prefixes/footnotes. field_context changes only job-local display values; it never mutates canonical state or retained output. Borrowed image/math object pointers remain valid for the immutable input lifetime.


## Book compatibility increment (Windows profile qualified)

field_context accepts an optional displayed section number separately from physical page/count. Its caches are job-local and canonical source/caches/history remain unchanged.


## Structured-report compatibility (implementation in qualification)

bookmark_fields is a job-local field-ID/display-value map used by the bounded pagination pass, independent from canonical field caches and note numbering.


list_markers retains source-order labels once per job so paragraph measurement can reserve a real marker/tab advance before pagination.

A borrowed ParagraphCache pointer connects this job to its one worker-owned measurement context. Note/field/image maps explicitly exclude context-dependent paragraphs from reuse. The pointer never escapes retained output and carries no GUI state.


## Immediate input refinement (SDK 0.41)

The restricted restart constructor borrows already validated inline picture
topology for ordinary body/table reflow. It has no notes, fields, list markers,
projected blocks or own spacing: the paginator uses unchanged canonical body
blocks and its shared spacing checkpoint. Its source snapshot and pointer owners
are retained by LayoutFlow. Natural paragraph measurement diagnostics are job-local.


## Frozen natural measurements (SDK 0.41)

An ordinary worker publication freezes private cache lookup maps while sharing
immutable copy-on-write natural line payloads. The owner thread may read those
maps during bounded paginator restart; it never reads the mutable worker cache or
changes its counters. Exact source owner/text/style/context and font-generation
rules still apply. Changed/object-dependent paragraphs shape normally. The model
retains no cache. The existing worker payload budget remains 128 MiB; concurrently
retained old/new generations can coexist, and maps add source-proportional metadata.
No natural glyph arrays are duplicated merely by freezing a generation.
