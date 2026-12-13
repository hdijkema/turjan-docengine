# document.cpp — implementation and ownership

The owner-thread command path is check_write -> copy the shared state root -> run
Edit against a private draft -> assign revision -> prepare listeners/history ->
atomic publication -> noexcept notification. EditingScope resets transaction state
even when a client action throws. No subscriber sees a half-applied batch.

Paragraph contents use copy-on-write: insert/erase create one changed paragraph;
append/split allocate fresh identities; join requires adjacency and retains the
first identity. Untouched paragraphs remain shared. ParagraphRegistry copies about N/256 block
references and detaches the affected 256-reference block. Controlled text commands
reuse sealed identity positions; general structural commands retain linear
rebuilding/validation. This does not claim O(edit) behavior for every command.
History shares these states and trims the oldest undo entry above its count bound.

validate_text delegates decoding to utf8proc_iterate with explicit lengths and
preserves original UTF-8 bytes. check_boundary is a byte-boundary check on already
validated text, not a handwritten Unicode/grapheme algorithm. LF remains text;
splitting is an explicit operation. Every published document has at least one
paragraph because no operation removes its last paragraph.

Undo/redo copy the selected state's shared registry root, assign a fresh revision,
prepare the opposite history entry, then publish. Allocation and validation that
may fail happen before publication. Atomic shared_ptr operations allow concurrent
snapshot readers; other methods reject non-owner calls. Callers hold Document
alive while using it. Worker readers should retain Snapshot rather than Document.

Observer tokens are weakly retained by Document. Connection destruction marks its
token inactive; this also disables a token already locked during delivery. The
listener list is copied before commit, so later subscriptions begin next time.
No callback may throw or mutate the document; a callback's host context is borrowed.
Observer records are pruned on observe. Token cancellation/lifetime changes belong
to the owner thread; this is not a concurrent event bus.

Contract tests cover Unicode, structural split/join, atomic failure, sharing,
history bounds/branching, callback cancellation/reentrancy, stale AI proposals,
and background snapshots. No storage, Word calls, networking or FLTK occurs here.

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
inputs; setters validate via style.cpp. Split copies formatting; join uses the
first style. See style.h.design.md and API.md for the deliberately limited model.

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

Phase 3.1: append/split/join maintain owning story blocks alongside paragraph
allocations. Joining validates story-block adjacency. Every changed draft validates
canonical topology before publication. New remove mutation maps collapse deleted
paragraph ranges; existing exact history restores them. track/bookmark creation
reject cross-story endpoints. Structural operation bodies live in structure_edit.cpp.

## Group publication and imported state

edit_impl prepares the same draft/listeners/range changes as before. For a matching
nonzero merge token, copy the previous history entry and append mutation maps
before publication; retain its original state/range restorations. Allocation
failures therefore still publish nothing. Undo/redo close merge_group_. Their
existing inverse/forward maps also handle ranges registered during a group.

The restore constructor delegates to an ordinary new Document, then deep-copies
all recovered state/paragraph allocations. Validate text, style names/families,
bookmark names, field metadata, topology/page/style and an ID frontier above all
current IDs before publishing. checkpoint returns that frontier with one snapshot.
No history, view pointer or platform/storage dependency enters the checkpoint.

## Structural editor caret reposition

LiveRange::reposition checks owner-thread access through value(), then changes
only that registration's transient endpoints. TextEditor supplies valid endpoints
after inserting a table. No canonical revision, stored field or observer notification
is added; the existing history metadata still restores the original body caret.

## Independent image import

Document(checkpoint) deep-copies each present ImageData alongside paragraph copies
before whole-graph validation/publication. This prevents external mutable aliases
from affecting the restored document. Ordinary edits/history retain shared const
resources without copying pixel arrays. The engine remains independent of file
codecs and SQLite; the host handles its versioned persistence.

## Character-span COW integration

insert/erase install mapped character spans alongside their changed text. split
slices spans into the two paragraph coordinates; join preserves right-hand default
font values as overrides under the left owner. set_style compacts newly redundant
spans. All replacements are private COW values before publication; original
mutation maps still govern bookmarks/live ranges. Checkpoint import additionally
validates character intervals/styles and retains deep ownership. No new history
mechanism or persistent database dependency is added.

## Managed styles, SDK 0.3

Restore accounts for definition IDs in the frontier and validates style graph/cache consistency; commit validates them before publication. Split retains definition/page-break metadata; manual set_style records changed explicit page boundaries on linked paragraphs. The named_styles module supplies command/resolution behavior.

## Anchor-safe case transformation

Edit::change_case privately converts text, recording a monotonic before/after byte
endpoint only when a scalar's encoded length changes. It remaps direct-span bounds
without deleting/reinserting text, then transforms bookmarks/fields through the
same map. Range preparation applies it before observers. For a valid scalar
boundary, upper_bound finds the preceding change and preserves its offset within
the following interval. Inverse mapping swaps keys/values for newly registered
ranges on undo; existing exact RangeRestore behavior remains.

This preserves internal metadata and both affinities, including UTF-8 shrink and
growth. Shared immutable map ownership keeps the existing noexcept endpoint mapper
nonallocating. A no-change conversion publishes nothing. Typelior tests cover
middle-word bookmarks/fields, styled spans, old and late live ranges, undo and redo.

## Checkpoint validation and whole-document replacement (SDK 0.20.1)

`validate_checkpoint` holds the deep-copy and validation that restored a Document
from a checkpoint; it additionally reports the lowest allocated identity (the fixed
body story is not allocated). `Document(checkpoint)` uses it for recovery.
`Edit::replace_document` reuses it for an imported graph: lowest identity below the
current frontier rejects, then each old paragraph is recorded as a `remove` mutation
toward the first new body paragraph (the same mapping table/block removal uses) and
the validated copy replaces the draft. Unlike removal it skips `transform_metadata`,
because bookmarks and fields of the old graph are discarded wholesale. `edit_impl`
still validates structure/styles, assigns the revision and saves tracked-range
restore data, so Undo/Redo, observers and recovery need no special case. Tests in
tests/document.cpp cover rejection atomicity, frontier, selection collapse/restore.

## D2 correctness increment (SDK 0.20.2)

A successful replace_document appends a document_replacement marker to the existing mutation log. Range transformation ignores the marker. Publication and Undo/Redo derive the flag from their respective log; concatenating grouped mutation logs retains it naturally, without another History data member. Edit, History, Document and canonical value layouts therefore retain their existing sizes. Invalid replacements never notify. File names and save policy remain outside the engine. Tests cover invalid proposals, ordinary adjacent edits and grouped replacement history.

## Ordered paragraph insertion

append_paragraph delegates to insert_paragraph at blocks.size(). The latter
validates before allocating, chooses a nearby direct paragraph for late undo
ranges and inserts only the new block identity at the requested boundary. Mixed
table-only replacement needs this concrete primitive; existing split/join and
publication/history remain unchanged. Core contracts and mixed-selection tests
qualify append compatibility, placement and rollback.

## Hyperlinks follow text primitives (2026-12-09)

Insert/erase/split/join and Unicode case mapping install hyperlink ranges in the same COW paragraph as text/character spans. Strictly interior typing extends a link; edge typing stays outside. Deleting all linked text removes empty metadata. Paragraph split projects both parts, join coalesces equal adjacent targets. Whole-document replacement and history copy the owning paragraph values; no independently mutable range registry is introduced.


## Single-level lists (2026-12-09)

Split copies list membership to both paragraphs; join retains the first paragraph. Checkpoint frontier validation includes list IDs so recovery/whole-document replacement cannot reuse them.

## Atomic inline note references (2026-12-09)

Edit::erase first identifies owned inline notes whose source slot lies in the
validated scalar interval. remove_owned_content deletes their complete ownership
closure and maps note-content ranges to the parent erase start. It deliberately
leaves slot text for the one original erase; the paragraph index is resolved again
after child registry removal. Existing metadata/character/hyperlink transforms then
project the same source erase. Ordinary/literal/legacy attachments are unchanged.

The erase lookup builds a local set of selected bookmark IDs and intersects it
with managed objects, avoiding a nested all-notes/all-bookmarks scan for ordinary
source deletion. The existing closure/validation cost remains unqualified at scale.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Managed field source atoms are removed with their metadata before source-anchor projection. insert_field owns an after-affinity source slot; remove_field removes its atom. set_property changes one custom string property in atomic history without touching field source positions. Checkpoint admission accepts typed cached fields and validates the whole graph.


## Book compatibility increment (Windows profile qualified)

Splitting preserves section_end on the trailing new paragraph only. Joining removes the intervening section boundary and retains the trailing section format. Ordinary immutable history restores the exact source graph.


## Structured-report compatibility (implementation in qualification)

Recovered ContentsIndex IDs participate in the common identity frontier. Explicit bookmark removal removes its index definition; scalar control metadata remains part of its ordinary Field value and atomic Undo snapshots.


Edit::set_control_value is the local-value transaction entrypoint: preserve the source atom, ID and metadata, validate dropdown displays and explicit Gregorian ISO dates, leave identical values unchanged, and publish through ordinary atomic history. No clock or external binding is evaluated.


## Large-document increment (SDK 0.40)

Publication seals immutable registry indexes for initial/imported/edited/history-restored states. Unchanged topology shares index maps across history. Checkpoint admission still copies foreign image resources, but clones each shared input pixel object once and preserves internal sharing; host mutable aliases cannot enter a published snapshot.

## Immediate typing increment (SDK 0.41)

Controlled inline replacement validates the touched paragraph, character/hyperlink spans and style, then shares proven unchanged registry indexes. General edits still validate complete topology/styles. Foreign checkpoint admission detaches every borrowed registry before publication. Metadata transforms isolate only registers containing affected endpoints; both mutation paragraph identities are considered for split/join/remove.


## Immediate input refinement (SDK 0.41)

The private inline draft receives its proven unchanged topology index before applying the fixed primitive, eliminating registry-length searches during erase/insert/format. General callbacks do not receive this privilege.


## Paragraph reference blocks (SDK 0.41)

Canonical revisions now share ParagraphRegistry blocks of 256 immutable paragraph
references. Inline writes detach one block; structural insertion/erasure remains
linear. Const iteration/indexing preserves source order, identities and ownership.
The registry is random access, not contiguous. Foreign admission still isolates
pre-existing mutable aliases. The adjacent paragraph_registry.h design documents
these public borrow/failure contracts. Checkpoint v38 and DOCX fields are unchanged.


Contents-index extents can become reversed or overlap when endpoint affinities
transform during text insertion. The fixed inline command uses complete graph
validation/general invalidation whenever indexes exist. A collapsed extent with
opposite endpoint affinities rejects insertion atomically; the regression was
observed failing before this guard and passing after it. This does not relax
metadata validation to achieve the ordinary-body latency target.


New metadata with cross-range constraints must extend the fixed-command proof
or use general validation/invalidation, as contents indexes do. The optimization
is not permission for arbitrary edit callbacks to bypass graph validation.
