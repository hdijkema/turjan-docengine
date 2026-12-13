# document.h — public C++ document contract

This is the first implemented component core, not a complete word-processing model.
There are no FLTK headers or runtime services in this header.

`Paragraph` holds a stable, never-reused ID and valid UTF-8. LF is a soft line break
within a paragraph; structural paragraph boundaries live in the state's registry.
NUL and CR are rejected. Byte positions must be UTF-8 codepoint boundaries; these
are transaction-local coordinates, not automatically grapheme-aware carets; LiveRange handles now provide tracking.

`Snapshot` owns an immutable `DocumentState` and immutable paragraph allocations.
It can survive its Document and be read on worker threads. Callers must not cast
away constness. `Document` owns the current atomic snapshot and bounded shared
history; commands, subscription operations and history queries use its construction
thread. This deliberate contract keeps mutation serialized while background saves
or AI requests safely read frozen state. Document destruction cannot race a method.

`edit(label, action)` gives a temporary noncopyable `Edit` object. Insert, erase,
append, split and join modify a private draft. It is valid only during the action;
raw Position values retained beyond it have no live-anchor semantics. Exceptions
discard the entire draft. Reserved IDs may be consumed by an aborted action;
published content, revision and history remain unchanged. Empty inserts/erases
produce no commit. A sequence that changes then restores text is still a commit.

`edit(expected_revision, label, action)` is the AI/background proposal boundary.
A mismatch raises `RevisionConflict` before invoking the action. Revisions increase
on undo/redo too, so restoring text cannot make an old proposal current again.
Undo restores shared state; redo restores the corresponding later state. A new
edit clears redo. Labels describe whole actions; clear_history releases history
without modifying current content or externally held snapshots. The count limit
is configurable at construction; byte/age-based history policies are not present.

`observe` returns a move-only `Connection`. Retain it for as long as notifications
are wanted. A noexcept callback receives before/after snapshots after publication
and may read, subscribe or disconnect. Commands from an action/notification throw
logic_error. Disconnection suppresses a pending callback from the same notification.
Recipients must stay alive until disconnection and use the owner thread.

Types/ranges/UTF-8 errors use invalid_argument/out_of_range; revision/ID exhaustion
uses overflow_error. Owner/reentrancy failures use logic_error. API 0.2 remains
experimental. Sparse character spans and nested tables are implemented; DOCX,
review metadata and an AI service remain open. Layout is optional and persistence
belongs to the host. See API.md and Typelior feature tests.

## Phase 2 additions

LiveRange owns a small owner-thread RangeState; Document keeps weak registrations.
`track` validates endpoints against the current snapshot outside an action or
notification. Values are updated before observers see the new snapshot. Handles
can outlive Document and freeze; view selection changes use replacement handles.

Edit records elementary Mutation maps alongside the private draft. Before commit,
prepare_ranges calculates all endpoint updates and retains exact before/after
bookmarks in the History entry, weakly referencing handles. This recovers deleted
coordinates on undo and paragraph identity on split/join. Late registrations map
through reversed operations and are added to bookmarks for future redo. Redo/undo
prepare opposite history entries before publishing. publish_ranges is noexcept.
Expired handles are skipped and pruned on registration. Initial range lookup and
bookmark matching are linear; many retained ranges need performance measurements.

utf8proc_iterate and utf8proc_grapheme_break_stateful provide validated Unicode
cluster boundaries without changing authored bytes. Primitive edit positions
remain codepoint boundaries. Paragraph styles and page setup are immutable snapshot
inputs; setters validate via style.cpp. Split slices character spans and copies defaults; join keeps first paragraph
defaults and preserves right effective character formatting as needed. See style.h.design.md and API.md for the deliberately limited model.

## Revisioned semantic metadata

Bookmark/Field values now belong to DocumentState snapshots, not view subscriptions.
Edit validates/adds/removes them; IDs share the existing monotonic document-local
allocator, so rollback/undo never recycle identities. Each elementary text edit
calls transform_metadata immediately on its draft, reusing transform's noexcept
anchor map. Objects created midway through an action follow subsequent operations
only. Snapshot rollback/undo restores their exact values without live-handle history.
Metadata vectors are copied with the state; scalability needs measurement.

Removing a bookmark retains dangling target IDs in fields; evaluation reports them
instead of silently reconnecting a reused label. The first field profile is anchored
semantic objects only; inline object geometry, cursor/deletion slots and rich results
remain future run-model work. fields.h/fields.cpp supply a pure snapshot projection;
Typelior's headless model scenarios cover the revision/history/context boundaries.

Unicode qualification update: utf8proc 2.12.0/data 18.0.0 is required by the package
and exposed read-only through unicode_version(). Runtime data version and existing
grapheme cases are checked without changing authored UTF-8 or coordinate semantics.
See ADR-025 for upstream conformance and installed-consumer evidence.

Phase 3.1 adds canonical stories/tables/objects and a read-only Edit::state draft.
Paragraph storage is now a registry; block order owns join/split/REF semantics.
See docs/STORIES.md and structure.h.design.md for compatibility, graph validation,
structural deletion, anchor protection and the shared history contract.

## Step 4.1 undo groups and recovery import

DocumentCheckpoint captures a snapshot and allocator frontier on the owner thread.
The restoring constructor deep-copies inputs and validates UTF-8/style/metadata,
complete topology and next-ID safety before replacing its newly constructed state.
Recovered documents get a new owner and empty transient history, retaining authored
IDs/revision/frontier. This is an engine boundary, not a storage format.

new_edit_group allocates transient tokens; edit_grouped coalesces only a consecutive
matching merge chain. Every edit still publishes/observes its own revision. Undo,
redo and unrelated edits close the chain. Complete primitive maps and original
range registrations remain available for exact grouped undo/redo. See EDITING.md.

## Structural-command caret identity

LiveRange has a private TextEditor-only reposition operation. After a successful
structural transaction, the editor may set already-validated endpoints without
replacing its tracked registration. This retains command-specific pre-edit undo
metadata. It is owner-thread-only and is not a public unvalidated range setter.

## Image resource command

Edit::add_image(anchor, geometry, width, height, rgba) requires a collapsed existing
bookmark and valid FrameGeometry/ImageData input. It returns a new anchored-image
ID and owns copied decoded pixels. It belongs to the caller's existing atomic
transaction/history; failures publish nothing. This low-level API adds resource
ownership only, with no implicit image marker, layout or GUI command.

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

## Sparse character formatting, SDK 0.2

Paragraph now owns characters beside its text and paragraph defaults/layout. The
new vector changes its native C++ layout: rebuild all static consumers against
engine 0.2. No native struct bytes are a storage format. character_style_at returns
a borrowed effective value; character_spans owns a complete projection. Both retain
UTF-8 byte coordinates. validate_character_spans enforces canonical sparse data.

Edit::format_characters(id,first,last,patch) requires scalar UTF-8 boundaries and
changes only font values, with empty ranges/no-value changes publishing nothing.
clear_character_styles removes overrides; set_style replaces defaults/layout while
retaining nonredundant direct values. Selection/caret policy belongs to TextEditor.
Imported checkpoints deep-copy and validate all spans before publication. Existing
text/structure IDs and anchor maps remain authoritative; formatting alone moves
no range and allocates no identity. See character_format.cpp.design.md.

## Managed styles, SDK 0.3

NamedStyle is a snapshot-owned stable ID/key/name plus optional font/layout definition and base/next references. Paragraph links and explicit page-break overrides accompany resolved caches. add/update/remove/apply use the existing global frontier, COW and atomic history. find_named_style lends a snapshot/draft reference; resolve_named_style returns an owned value. SDK 0.3 changes native layouts. Direct paragraph groups and full resolved text overrides remain bounded precedence, not complete Word styles.

## Character appearance, SDK 0.4

character_patch projects every resolved property, including explicit none/auto.
Editing/replace/clear/case paths use it so appended appearance cannot disappear.
apply_character_patch overlays then validates the complete resolved result.

## Case transformation map

Edit::change_case applies Unicode simple conversion to scalar-aligned text while
retaining span styles and every metadata/live endpoint. CaseChange is declared in
the document API and reused by TextEditor. detail::Mutation::text_transform owns a
shared immutable sparse map of absolute UTF-8 length-change endpoints. Ordinary
ASCII casing needs only the initial identity point. Copies through history are
cheap/nonallocating; mutation records/maps are never persisted.

## Indexed table band removal

SDK 0.8.1 adds remove_table_row/column(table,index), zero-based with out-of-range
rejection. Removes nested ownership atomically, retaining surviving row-major cell
IDs. Ranges collapse to offset zero in the corresponding next band, else previous;
last-band removal removes the whole current table and exits to its parent. Undo
restores exact registered endpoints and resources. No public value layout or
serialized field change. The ownership closure helper remains private to Edit.
See [API](../../API.md#table-band-deletion-sdk-081-2026-12-03).

## Preferred table widths (2026-12-04)

set_table_column_widths(table,widths) is owner-thread and atomic. Empty restores
automatic mode. Validate before mutation; unknown IDs/invalid count/range reject,
equal widths are a no-op. No text/range transformations or ID allocations occur.
Public Table grew in SDK 0.9; rebuild static consumers.

## Structural tables, SDK 0.10 (2026-12-04)

Edit adds clear_table_cells(table, unique root stories) and set_table_properties(table, values). Both validate before mutation within the caller transaction. Clear retains selected cell stories and removes their owned contents; properties assign validated metadata/geometry with equal-value no-op behavior.

## Spanning cells, SDK 0.11 (2026-12-04)

Edit adds atomic merge_table_cells and split_table_cell. New-cell creation/table normalization are private helpers shared with band editing. Merge preserves complete blocks/IDs; split refines shared axes and retains contents top-left. No caller receives mutable draft references.

## B.2 (2026-12-04)

Add Edit::split_table and join_tables. Split returns a fresh lower ID and inserts one parent separator; join retains first ID and removes only eligible empty gap. All cell/content IDs survive, metadata is not silently discarded and the enclosing Document edit supplies atomic rollback/history.

Qualification lives in Typelior: table_topology.cpp, SQLite reopening, native shared views and table layout/PDF cases.

## Vertical cell alignment (2026-12-04)

Edit::set_cell_vertical_alignment accepts a valid cell StoryId and top/center/bottom. Invalid owners/enums throw before publication; identical values are no-ops. One edit can apply multiple owners with normal atomic history and without rewriting paragraphs.

## Row heights (2026-12-04)

set_table_row_height validates a private candidate, preserves text/owner IDs and treats equal values as a no-op. One transaction can change a selected set atomically. All-auto storage retires back to the historical implicit profile.

## Table sections 1.2/1.3: sizing and cell geometry

set_cell_margins changes a valid existing root cell owner; equal values are no-ops and invalid margins reject. Nested cells remain independent; immutable snapshots/history retain the property.


## Table appearance extension

Shared logical-grid border overrides and cell-owned shading are validated and remapped through structural edits. Completed layout resolves presets and visible segments; Cairo consumes that same geometry for screen/PDF. See docs/TABLE-APPEARANCE.md for bounds, inheritance, merge/split and verification contracts.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

## Repeated header increment (2026-12-05)

set_table_header_rows is the validated, no-op aware atomic edit entrypoint; see docs/TABLE-HEADERS.md.

See engine docs/TABLE-HEADERS.md and Typelior [table chapter](../../../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) for contracts, qualification and open flow limits.

## Cell options and live margin defaults (SDK 0.19.0, 2026-12-07)

Story now owns CellOptions: wrap_text, fit_text and inherit_margins. Defaults are
wrapping on, fit off and table-margin inheritance on. TableProperties owns four
bounded default cell_margins. cell_margins(table,story) is the common resolution
boundary used by validation, recursive layout, intrinsic fitting, rotated text,
continuation and host controls; nested tables resolve their own defaults.

set_cell_options retains source IDs/text/styles; opting out of inheritance
materializes currently visible padding. set_cell_margins changes explicit padding
and disables inheritance only when the requested resolved value differs. Row/band
and cell splitting copy the neighboring owner's options. Ordinary immutable
snapshot/history transactions restore policy and physical frames together.

This adds public model/layout data: rebuild all static consumers against SDK
0.19.0 and writer 0.1.14. Host conditional checkpoint v21 stores policy/defaults;
legacy default profiles retain their earlier exact encoding and inferred policy.
See writer ADR 088 and host QUALITY.md for evidence and compatibility limits.

## SDK 0.19.3: atomic floating placement

set_object_placement updates one image/text-frame anchor and existing FrameGeometry.
It preserves IDs/content/pixels/linked frames and rejects footnotes, noncollapsed
anchors, invalid sizes/wrap and self/descendant anchoring. Equal placement is a
no-op. A private candidate is fully validated before changing even the Edit draft;
no serialization/type-layout change or floating renderer is implied.

## replace_document (SDK 0.20.1)

Replaces the whole draft with a validated imported checkpoint in one edit. The
shared `validate_checkpoint` (also used by `Document(checkpoint)`) deep-copies and
validates the graph and reports its lowest allocated identity; every identity must
be at least the current frontier. Old paragraphs become `remove` mutations aimed at
the first new body paragraph, so tracked ranges collapse there and history restores
them exactly. The frontier advances to the imported one, never backwards. Failure
leaves draft and history unchanged. It is not a merge or partial import.

## D2 correctness increment (SDK 0.20.2)

SDK 0.20.2 adds Change::document_replaced, true for a successful whole-document replacement and Undo/Redo crossing it. Ordinary edits/Undo/Redo report false, even adjacent to an Open history entry. Grouped history retains the flag if any grouped edit replaced the document. This is transient notification metadata, not authored content or recovery data. Rebuild consumers with the updated Change header; the host can invalidate an unsafe file association without interpreting labels or guessing IDs.

## SDK 0.22 mixed selection values and ordered paragraph insertion

BlockSelection describes an inclusive interval in one owning story, with exact
paragraph boundary Positions. A boundary table is selected as complete structure.
It is transient geometry/command input, not a persisted document property.
Edit::insert_paragraph(story,before,text) adds at a validated ordered boundary;
append delegates to it. IDs and range/history maps use the existing append
mutation, with a nearby direct paragraph fallback. No existing blocks are moved.

## Semantic hyperlinks (SDK 0.24) (2026-12-09)

Paragraph owns canonical HyperlinkSpan values with half-open UTF-8 byte coordinates, opaque target and tooltip. They are separate from character appearance and have no filesystem/network behavior. hyperlink_at returns a snapshot-borrowed hit; end is excluded. Edit::set_hyperlink replaces/removes a scalar-aligned interval atomically, retaining untouched fragments and coalescing equal neighbors. Recovery validates targets, order and bounds. Appending the public paragraph field requires rebuilding static consumers.


## Single-level lists (2026-12-09)

ListDefinition owns single-level counter kind/start/pattern; Paragraph.list owns membership. find_list borrows immutable definitions and list_labels returns owned derived labels. Edit::add_list/set_paragraph_list use the existing global monotonic identities and atomic history. Chapter/style-linked lists are outside this first profile.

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

Edit::insert_note(Position, AnchoredKind) is the source-addressable insertion
entrypoint for footnotes/endnotes in body/cell text. It inserts one UTF-8 U+FFFC,
creates an exclusive generated-name bookmark and uses existing object/story
allocation. Document::edit owns rollback/publication; invalid kind/UTF-8/owner
rejects. Erase and explicit object removal remove both slot and ownership; Undo
retains IDs, note content and live ranges. This does not admit note layout/DOCX.

## Note policy/appearance increment (2026-12-09)

DocumentState appends NoteSettings, copied by immutable checkpoints and history.
Edit::set_note_settings validates before assignment; equal settings do not publish
a revision. Numbering projections are declared separately in notes.h.


## DOCX note parts and authored markers (2026-12-10, SDK 0.32)

Edit::set_note_marker validates a resolved marker for a managed note before assigning within atomic snapshot/history. Null resets to the derived default; equal values are no-ops. It never rewrites prose/reference spans. Invalid styles/owners cannot publish a revision.


## Default headers and inline pictures (SDK 0.33)

SDK 0.33 adds one optional default repeating header binding and its physical top distance. `Edit::ensure_header` creates/returns a nonempty independent story; `insert_image` validates/copied RGBA pixels before adding an exclusive U+FFFC atom. Both use the existing atomic edit/history and stable-ID space.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Named styles may bind/inherit list definitions. ListDefinition families retain level/root/marker appearance; label projection is derived. DocumentState retains distinct first/default headers, custom UTF-8 string properties and atomic typed fields (page/count/cached property/static date). Edit exposes header selection, field insertion, metadata mutation and immutable expression insertion/replacement; snapshots own these values and ordinary history applies.


## Book compatibility increment (Windows profile qualified)

SectionProperties, paragraph section_end, document final_section and mirror_margins retain authored book structure. Footer bindings own normal stories. Split moves a boundary to its trailing paragraph; join retains the trailing format. FF is a source hard page break, distinct from soft LF.


## Structured-report compatibility (implementation in qualification)

SectionProperties now retain independent default/first/even header bindings and header distance. ContentsIndex owns an editable ordinary bookmarked result range and inert TOC instruction. Field can retain typed local content-control metadata. All are immutable snapshot values with atomic history; no XML nodes or external synchronization enter the model.


set_control_value mutates only a local scalar cached value/date at a valid FieldId. Dropdown changes must match a display item (the current imported value can remain); calendar validation rejects impossible dates before publication. Source text/IDs/choices/formatting remain intact.


## Authored font alternatives (scientific profile)

DocumentState.font_alternates owns document-declared fallback family names independently from character styles. The host resolves installed availability; the engine retains names and validates bounded acyclic chains without OS discovery or font substitution. Default empty preserves older documents.


## Margin-relative sidebar increment

DocumentState.auto_hyphenation retains the Word setting independently from per-paragraph suppress_auto_hyphens. It does not imply a dictionary-based breaking engine. DOCX and conditional recovery v37 preserve it so a save cannot silently disable Word hyphenation.


## Large-document increment (SDK 0.40)

DocumentState now carries a private derived publication index and is default/copy constructible rather than a public aggregate. Public authored registries stay unchanged. A copied candidate cannot use the original state index; only publication seals a new owner. Derived lookup data is absent from DOCX/recovery.

Published lookup also retains a weak control-block lifetime, not merely an address. A copied index cannot revive when an allocator reuses its former state address. The core contract recreates a different candidate at the exact same storage address to exercise this failure mode. Sealing takes the actual shared state owner.

## Immediate typing increment (SDK 0.41)

SharedVector registries retain value semantics and share unmodified revisions. ParagraphRegistry shares immutable paragraph-reference blocks; mutable access detaches one block. Private replace_inline is accessible only to TextEditor, constructs its own erase/insert/format action and forbids structural/object atoms. Change.inline_text identifies this proven local write set; general callbacks retain full validation.

## Existing-table movement
`Edit::move_table(id,before,placement)` requires a body table and direct body paragraph, checks owners/position before mutation, moves that block before the paragraph and sets canonical placement. Cell/paragraph IDs, text, styles and tracked ranges retain their identity. The enclosing Document edit owns one atomic Undo. Layout feasibility is a separate private host preflight; invalid graph ownership rejects immediately.
