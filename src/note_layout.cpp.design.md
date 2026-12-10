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
