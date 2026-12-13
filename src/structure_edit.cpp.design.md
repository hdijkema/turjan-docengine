# Atomic structural editing

This file implements concrete Edit operations on the canonical DocumentState:
insert_table, add_anchored_object, add_image, link_text_box, remove_table and
remove_anchored_object. The existing transaction/allocator/publication code stays
in document.cpp. No independent structure undo stack or second text model exists.

Table insertion validates its block index/dimensions, allocates row-major cell
stories and their empty paragraphs, then inserts the table block into its parent.
Objects require an existing collapsed bookmark and positive frame geometry. First
boxes/notes allocate a story; link_text_box extends only a tail and reuses that
story. Final Document validation rejects attachment cycles or malformed drafts.
Uncaught operation failures abort the complete edit; IDs consumed by it stay lost.

remove_structure computes a closure of owned tables/stories plus objects anchored
in removed content. Removing any linked frame removes its whole flow. Nested notes,
tables/frames and metadata disappear in the same revision. External fields retain
their target IDs as missing; external, unused attachment bookmarks are retained.
Live-range paragraph-removal maps collapse deleted positions to an attachment or
parent paragraph. Exact range history restores original endpoints on undo/redo;
late handles acquire matching history bookmarks through the existing machinery.

Append's compatibility overload targets body_story; story-aware appends establish
block ownership immediately. A late range in a new table cell maps to the parent
insertion boundary when creation is undone; generic new stories retain the body
fallback. Split retains ownership; join requires consecutive
paragraph blocks within one story and cannot jump over a table.

Publication, rollback and immutable reader correctness are exercised in Typelior's
tests/model/structure.cpp. There is no row resize/move/span API yet, no frame
rewiring or layout/wrap implementation in this file. Image resource ownership is
described below.

## Table insertion undo fallback

Edit::insert_table records the nearest preceding parent paragraph end, otherwise
the first following paragraph start, as the inverse append map for each initial
cell paragraph. This supplies a valid parent insertion boundary even for live
carets registered in a cell after insertion, whose exact pre-command range is
unavailable. Existing pre-command registrations still restore their exact values.
Only transient mutation/history metadata changes; topology and checkpoint encoding
are unchanged. The editable-table scenario tests this late-registration path.

## Adding owned image pixels

add_image constructs a validated immutable ImageData before changing the draft,
then reuses add_anchored_object for attachment validation and the shared ID space.
It attaches that allocation to the newly appended image object. Existing structural
ownership deletion releases current-state references; older snapshots/history keep
pixels alive and undo restores the same allocation. No separate asset registry,
manual garbage collection or storage dependency is introduced.

## Insert table rows and columns

Edit::insert_table_row/column(table, before) accepts an index including the end and
preserves every existing cell/story/paragraph ID. Result dimensions are bounded to
64 each; invalid index/dimensions reject before mutation. insert_table_band builds
new row-major membership, allocating only the inserted cells and empty paragraphs.
Each copies the adjacent cell's first direct paragraph style, clearing unsupported
page-break-before. Direct paragraph lookup does not assume a cell starts with one,
so existing nested model topology is preserved through nested layout.

Initial append mutation maps point to the corresponding neighboring paragraph at
offset zero, giving late-created cell carets a valid inverse boundary. Normal exact
history still restores pre-command registrations. One enclosing Document edit
publishes all cells/dimensions atomically; failure publishes nothing and IDs are not
reused. Existing bookmarks/fields and surviving cell text remain unchanged.
No new stored field, schema or dependency is introduced.

## Managed styles, SDK 0.3

Inserted row/column cells apply the neighboring paragraph definition before copying its resolved/direct groups and clearing page-break-before, preserving actual style links for later updates.

## Band deletion and shared ownership closure

remove_table_band validates the graph/index, copies the original rectangular
membership and computes retained cells plus per-deleted-root neighbor fallbacks.
The next row/column wins, otherwise the previous; the other coordinate survives.
Last-band removal delegates to remove_table. Other cases replace the membership,
then invoke private remove_owned_content for each removed cell story. The closure
collects nested tables, objects/linked stories and owned paragraphs before erasing
bookmarks/fields and recording the existing removal maps. Only Document commit
validates/publishes; exceptions discard the draft. Surviving IDs and text stay put.
Whole-table/object deletion uses the same helper with its established fallback.
See the core host table_removal test for edge, nested and history contracts.

## Preferred table widths (2026-12-04)

Preferred widths copy with immutable tables. set_table_column_widths validates a
private candidate before touching the draft. Column insertion duplicates its nearest
neighbor width (the preferred extent can grow); deletion erases that column's
width. Row changes retain the vector. All participate in one ordinary history entry.

## Structural tables, SDK 0.10 (2026-12-04)

clear_table_cells validates current unique member stories before removing their nested ownership/objects/fields and joining/emptying direct paragraphs while retaining the first root paragraph. Existing closure/maps retain resource and Undo semantics. set_table_properties validates then assigns; equal properties do not publish a revision.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

Band insertion/removal resolve old and neighboring cell owners through the
shared table_cell_at boundary before changing the private draft. Existing stable
IDs, nested cleanup and endpoint maps are preserved; no band behavior or storage
format changes in this preparation increment.

## Spanning cells, SDK 0.11 (2026-12-04)

Band insertion expands crossing spans and creates only uncovered new owners. Removal shrinks/reanchors surviving owners and routes completely removed stories through the existing nested cleanup/range maps. New-cell style inheritance and normalized assignment are shared with table_edit.cpp.

## Row heights (2026-12-04)

Inserted rows inherit the nearest original row property; deletion removes the indexed row property. Column edits preserve row metadata. Existing ownership/selection/history maps remain unchanged.


## Table appearance extension

Shared logical-grid border overrides and cell-owned shading are validated and remapped through structural edits. Completed layout resolves presets and visible segments; Cairo consumes that same geometry for screen/PDF. See docs/TABLE-APPEARANCE.md for bounds, inheritance, merge/split and verification contracts.

## Repeated header increment (2026-12-05)

Insert/delete inside a header prefix adjusts its count; insertion at the boundary remains data.

See engine docs/TABLE-HEADERS.md and Typelior [table chapter](../../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) for contracts, qualification and open flow limits.

## SDK 0.19.3: reuse frame placement

set_object_placement resolves the original object, reuses check_object_anchor and
check_geometry, and returns on equal values. It copies draft metadata, changes
only the selected anchor/frame and runs validate_structure before assigning the
candidate and setting changed_. Paragraphs and image pixels remain shared/immutable.
This catches ownership cycles without manual rollback, including when a caller
catches errors inside one edit. It is an accepted-edit boundary, not a high-rate
mouse-preview path. Host tests qualify linked/table frames, invalid proposals,
no-op, history and existing checkpoint recovery; layout/UI remain future work.

## Endnote ownership increment (2026-12-09)

SDK 0.27 / writer 0.9 append distinct endnote object/story roles while retaining
all historical enum values. Existing collapsed-bookmark ownership, text editing,
structure deletion, live ranges and Undo remain authoritative. Validation requires
a matching note role and forbids floating placement. Typelior selects checkpoint
v27 only for endnotes, widening enum admission only at that version; v1-v26 bytes
and note-free documents keep their previous profile. DOCX, numbering, layout and
native note navigation remain explicit later gates; no file admission is added.
See ADR 103 and the synthetic typelior-endnote-model regression.

## Atomic inline note references (2026-12-09)

insert_note inserts source text, generates a collision-free internal bookmark
name, then reuses add_anchored_object and marks the new note as inline. Explicit
removal runs the existing ownership closure before erasing the surviving parent
slot, avoiding recursive note removal. The closure also removes exclusive internal
anchors, including notes in deleted nested cells, while caller bookmarks remain.
Body insertion, case mapping and paragraph split/join retain the same anchor maps.

## Note policy/appearance increment (2026-12-09)

insert_note applies ScriptPosition::superscript to the newly inserted source slot
inside the same edit before creating its exclusive bookmark/owned story. Other
font attributes inherit from the insertion position. Existing recovered references
retain their authored spans; numbering is projected separately through notes.h.


## Default headers and inline pictures (SDK 0.33)

ensure_header allocates one root-owned story and empty paragraph. insert_image copies validated pixels, inserts one U+FFFC, creates an exclusive after-affinity bookmark and ordinary image object. Existing erase/remove_owned_content handles deletion/Undo. Inline pictures reject floating offsets/wrapping/z-order.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

ensure_header selects default or first-page binding explicitly and enables titlePg for the latter. Managed inline images reject page-relative geometry; floating placement belongs to distinct text-box ownership.


## Final memo integration

Ownership cleanup uses exact text-owning kinds (text boxes and notes). A mathematical object, like an image, owns no story; deleting its atom or attachment cannot enqueue the main body story for removal. Whole-body replacement retains independent first/default headers and their fields.


## Structured-report compatibility (implementation in qualification)

Removing owned paragraphs/stories removes indexes whose bookmarked ranges no longer exist. Metadata never outlives its source graph; Undo restores the whole previous immutable state.


## Shared registry storage (SDK 0.41)

General structural/style commands explicitly detach the owning standard vector before erase_if. Untouched registries remain shared across immutable snapshots; existing atomic graph validation and history semantics are unchanged.


SDK 0.41 installs ParagraphRegistry with shared reference blocks. Structural
predicate deletion uses its private-rebuild erase_if operation rather than a
contiguous std::vector overload; unchanged paragraph objects remain shared. Core
controls cover block-boundary edits, immutable copies, iterators and foreign aliases.

## Moving real table blocks
`move_table` first validates placement and both source owners against copied body blocks. It then erases/inserts the same table block and applies properties without touching owned cell stories or paragraph registries. A failed Document transaction publishes nothing. `set_table_properties` also rejects floating placement on nested/header/note tables before changing its draft.
