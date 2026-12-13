# Note admission and derived reading order

The constructor reuses note_labels for canonical reference order and validates each
owned note story. It appends original body blocks, then each original note story's
blocks for endnotes only. Footnote labels instead feed the footer allocator.
paragraph_spacings is called separately per real story, so contextual
spacing never leaks across body/note boundaries. Owner arrays delimit keep chains.

References retain source U+FFFC spans. Prefixes use the number plus a nonbreaking space and a
derived superscript style based on the first note paragraph. They have no editable
source bytes. All labels/styles are owned values; the immutable state is borrowed
only during the job. No import, persistence, native widget or font resource owner is
introduced. Layout/renderer/viewport probes qualify geometry and bounded rejection.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

Explicit NoteMarker supplies the generated prefix style/gap without changing prose. Absent markers retain the existing superscript plus NBSP default. Hidden marker geometry still rejects. This same derived prefix feeds both note kinds and all retained painters.


## Default headers and inline pictures (SDK 0.33)

Image lookup resolves matching exclusive bookmarks in the immutable input. The admitted flow contains managed notes and inline images only; ordinary image metadata and floating text frames remain outside this layout profile.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


Image inputs are indexed once by paragraph/byte position per immutable job. Ordinary graphemes do not scan the object/bookmark registries; special editing boundaries are requested only for paragraphs owning note/image atoms. This avoids introducing a per-character object scan in note-heavy documents.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Per-job source indexes include managed math/image slots and separately derived fields. field_context rebuilds owned display labels from typed field values for one final page occurrence; note reference counters and footnote allocation never consume these labels. Bound nonwrapping page frames are admitted only for selected header anchors.


## Book compatibility increment (Windows profile qualified)

Page-field projection takes independent physical index, total page count and displayed section number. Footer fields use that context; footnote/endnote allocation stays separate. Only inline pictures enter the atom index; floating objects retain anchor placement.


## Structured-report compatibility (implementation in qualification)

Managed header frames/page fields accept any independently owned section header. Per-pass bookmark-page values are scratch projections; initial saved caches seed pagination and are never rewritten.


Per-job source-order list markers allow zero-hanging headings to reserve their first-line text start without inserting generated numbers into authored text.


## Scientific document increment (SDK 0.38)

The job-local NoteFlow registry admits floating images backed by pixels or an inert external link. It retains immutable object references; no URI fetching is added. Managed inline linked images use the existing source-slot map.


## Immediate input refinement (SDK 0.41)

The ordinary-flow restart overload avoids repeating note/list/field discovery
and whole-body spacing derivation after a controlled text commit. Its caller proves
the restricted profile and retains the immutable image objects through LayoutFlow;
normal full layout keeps the original validation/derivation constructor.


## Frozen natural measurements (SDK 0.41)

An ordinary worker publication freezes private cache lookup maps while sharing
immutable copy-on-write natural line payloads. The owner thread may read those
maps during bounded paginator restart; it never reads the mutable worker cache or
changes its counters. Exact source owner/text/style/context and font-generation
rules still apply. Changed/object-dependent paragraphs shape normally. The model
retains no cache. The existing worker payload budget remains 128 MiB; concurrently
retained old/new generations can coexist, and maps add source-proportional metadata.
No natural glyph arrays are duplicated merely by freezing a generation.
