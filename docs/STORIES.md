# Canonical stories, blocks and structural editing

Implemented in phase 3.1. The engine now owns topology and text in one immutable
DocumentState. There is no writable application sidecar or independent structure
history. The early Typelior graph remains historical architecture research only.

## Ownership and order

The body has reserved StoryId zero; existing initial ParagraphId 1 and allocated
ID behavior are preserved. All newly allocated paragraph/story/table/object/
bookmark/field IDs use the same document-local monotonic allocator. Undo or an
aborted action never makes consumed IDs available again.

DocumentState::paragraphs is now explicitly a storage registry. A Story's ordered
blocks determine document order. A block is a paragraph or table; cells own
row-major, independent stories, which can contain nested tables. Each story retains
at least one direct paragraph. A text-box flow owns one story even with multiple
frames. Notes own independent stories. Images store anchor/geometry and optionally
owned decoded pixels through add_image/ImageData. Rich object
layout, wrap contours and file decoding are not implemented here.

```cpp
document.edit("Table with content", [](turjan::Edit& edit) {
    using namespace turjan;
    const auto table = edit.insert_table(body_story, 1, 2, 2);
    const auto cell = find_table(edit.state(), table).cells.front();
    const auto paragraph = find_story(edit.state(), cell).blocks.front().id;
    edit.insert({paragraph, 0}, "Cell text");
});
```

The block index includes the end. New cells/notes/boxes start with an empty paragraph.
Edit::state is a borrowed const draft; IDs may be retained, references may not be
retained across mutations/action return. Snapshots remain immutable and independently
readable by workers. Helpers and mutation entrypoints are documented beside
[structure.h](../include/turjan/structure.h.design.md) and
[document.h](../include/turjan/document.h.design.md).

## Compatibility with earlier text/field APIs

append_paragraph(text) still appends to the body. The new overload takes StoryId.
Splitting inserts an adjacent paragraph block in the same story. Joining requires
two consecutive paragraph blocks in one story; registry adjacency is irrelevant,
and joining across a table/cell boundary rejects rather than discarding structure.

Bookmarks and tracked range endpoints must share one direct story. Body ranges can
span intervening table blocks as logical attachments. Plain REF currently rejects
an intervening table explicitly; it does not silently omit table text or flatten
cells. A future rich projection needs a declared table-text serialization profile.
Other REF text follows story block order and excludes unrelated secondary stories.
PAGE/PAGEREF/NUMPAGES still require explicit revision-bound layout occurrences.

Object attachments use a collapsed bookmark with the same affinity on both ends.
Text edits move it using existing anchor maps. remove_bookmark rejects a bookmark
still used by an object. First remove the object or its whole owning structure.
Linking boxes extends a tail with the same story; arbitrary rewiring is deferred.
Ownership/flow/attachment cycles and disconnected/orphaned content cannot publish.

## Deletion and history

remove_table removes its entire nested ownership tree. remove_anchored_object on
any linked frame removes the entire shared flow. Objects anchored inside removed
content are included in the closure. Owned paragraphs, bookmarks and fields are
removed in the same transaction; external REF targets retain missing stable IDs.
Unused external attachment bookmarks remain authored values.

Live selections in removed content collapse to a parent/attachment paragraph. Undo
restores exact paragraph IDs, text, topology, metadata and tracked endpoints; redo
also handles ranges registered after the original edit. Undoing new child-story
creation maps a late range to the body start until redo restores its original ID.

All potentially throwing validation/history preparation precedes publication.
Callbacks and background readers observe one complete revision. Initial registry
copies/linear lookups and full structural validation are not a claim of incremental
large-document performance. Storage, rich object layout, rows/spans, wrapping,
production review and import/export remain separate tasks.

## Evidence

Typelior's [canonical structure scenarios](../../FLTK/typelior/tests/model/structure.cpp.design.md)
exercise order, nested ownership/deletion, rollback, nonreused IDs, linked frames,
notes, stale/missing targets, old/late live ranges, field occurrences, malformed
cycles and concurrent immutable readers. Core/view installed consumers also create
a table using only public exported headers/targets. See the roadmap for current
test counts and remaining 3.1 work.

## Endnote ownership prerequisite (SDK 0.27)

Endnotes now have distinct appended object/story enum roles. Existing canonical
collapsed bookmark attachments, UTF-8 note stories, history and deletion closure
are reused unchanged; no second note registry or text copy exists. Both note kinds
reject floating placement. Host model/recovery tests cover distinct roles, body
reference movement, independent editing, deletion/Undo and invalid cycles. Note
numbering/markers, pagination, UI contexts and DOCX mapping remain unimplemented;
strict file/render gates are not weakened. See API.md and ADR 103.

## Atomic note source slots (SDK 0.28)

A managed reference occupies one U+FFFC scalar in a body/cell paragraph. Its
exclusive collapsed bookmark retains stable identity; a distinct note story owns
its body. The object flag is necessary: literal U+FFFC is still plain text.
Reference appearance can use ordinary character formatting on that source scalar;
this increment adds no generated numbers or output layout.

```mermaid
flowchart LR
    A[TextEditor selection and motion] --> B[editing_boundaries]
    B --> C[Canonical UTF-8 positions]
    D[Backspace / Delete / replacement] --> E[Edit::erase]
    E --> F[Remove note ownership and exclusive anchor]
    F --> G[One original source erase]
    G --> H[Document revision and Undo]
    H --> I[Conditional recovery v28]
```

Explicit object removal uses the same safe order: remove ownership, then erase
the parent slot. Mixed selections must let source erasure remove inline notes;
pre-removal would shift their saved byte endpoints twice. Nested table deletion
removes its owned notes through the existing closure. Plain copy is raw UTF-8 only;
rich note cloning, note editing contexts and file/render admission remain D8 gates.

## Numbering and reference appearance (SDK 0.29)

NoteSettings stores effective document policy. note_labels derives independent
foot/end labels from canonical body/table order; no number bytes enter the U+FFFC
source slots. Page restarts consume complete revision-bound reference occurrences;
a missing/stale context cannot produce guessed current numbers. The current model
has one section, so section restart retains intent within that section only.

Source spans own reference appearance; new marks are superscript. Normal prose
insertion/replacement must skip those managed marks when inheriting font attributes.
The marker remains selectable/formatable and explicit typing attributes still win.
The generated leading mark in the note story and custom separator appearance await
note-part import/layout; this is not a second formatted-text registry.

## Rendered endnote stories (SDK 0.30)

Owned endnote paragraphs retain their story/paragraph identities in LayoutResult.
Body/nested-table reference order determines the derived append order; registry or
object allocation order never substitutes for it. Number glyphs occupy one source
atom. Body-prefix glyphs precede source offset zero and do not enter copied text.
TextEditor can select/edit the independent foot/endnote paragraph story; ordinary
source deletion/Undo still owns closure and tracked ranges. Footnote rendering and
actual note DOCX parts remain unadmitted; core context support does not imply them.

## Rendered footnote stories (SDK 0.31)

Owned footnote paragraphs now participate in reserved page footers. Retained lines
keep original story/paragraph/source identities through continuation, local editing
and Undo. Generated prefixes have no source cells. FootnoteFlow owns only measured
glyphs and job-local cursors; NoteFlow shares canonical labels with endnotes. No
second note buffer or stored numbering/pagination result exists. Actual DOCX note
parts, authored marker/separator fidelity and the broader profiles remain open.


## Managed DOCX notes (2026-12-10, SDK 0.32)

Managed DOCX references now create the existing exclusive source atom/bookmark/object/story graph. Note bodies remain independent original paragraphs with local input/history. NoteMarker supplies leading generated appearance/gap without editable number bytes. Note-local links/bookmarks resolve in their own part; internal ownership bookmarks are never exported. Actual header/image ownership is still separate.
