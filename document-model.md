# Document model and editing

The authoritative model is the new C++ core selected in ADR-019. Implemented now:
immutable paragraph snapshots, atomic insert/erase/append/split/join, bounded shared
history and expected-revision checks for async/AI edits; live ranges with affinity,
stateful grapheme boundaries, resolved paragraph styles and physical page inputs;
canonical ordered stories/blocks, nested cell stories, linked text-box/note topology
and atomic structural history. See [STORIES.md](docs/STORIES.md).
See [API.md](API.md) for implemented semantics and limits.
The fuller semantic model below is the design target, not implemented functionality.

Document -> sections -> stories of paragraphs/tables; cells recursively contain
blocks. Runs carry text and character formatting. Secondary stories hold headers,
footers, notes and text boxes. Resources hold images/fonts; anchors specify inline
or floating placement, wrapping, z-order and paragraph/character/page attachment.
A page is calculated output. Numbering, bookmarks, links, fields with cached results,
cross-references, TOCs/indexes, comments, revisions and metadata are model concepts.
Paragraph marks, soft breaks, tabs, page breaks and section breaks stay distinct.
Review must include deletion and formatting as well as insertion.

## Positions and storage

Require stable node identities and explicit insertion affinity. Live positions
include story/node identity, offset unit and revision. Transform all view selections,
comments/bookmarks/ranges on edits; define collapse/invalidation on deletion. Glyph
indices are not text offsets.

OpenDoc SDK `Editor::byte_offset` converts **Unicode scalar counts** into UTF-8
bytes; its lower model has grapheme-oriented facilities. WordCraft positions use
story + structural path + byte offset with Arc-shared blocks. Qt/ZC4 can use UTF-16
code units. Bridges must name units and test combining accents, emoji ZWJ, bidi and
surrogate pairs. Never silently mix these units or split invalid UTF-8.

A rope/piece table is optional pending measurements. AbiWord has a real piece
table and grouped undo; OpenDoc uses exact inverse operations; WordCraft shares
blocks/styles/media with copy-on-write snapshots. Our first module shares immutable
paragraphs via shared_ptr<const Paragraph>; each state copies its paragraph vector.
It is O(paragraph count) at publication, not yet a large-document optimized store.

## Styles and provenance

WordCraft already has per-window state, but `Session::put_view` clamps positions
on changed revisions. Logical anchor rebasing needs a targeted test; validity of
an offset alone does not preserve attachment to the originally selected text.

Resolve defaults -> base-style chain -> paragraph style -> character style -> direct
overrides, with table/numbering/section rules explicitly mapped to engine semantics.
Detect cycles. The inspector needs effective value, origin, overridden candidates
and removal of direct formatting. Do not apply CSS selector specificity to DOCX.
Keep authored values, calculated formatting and physical layout separate. Pin fonts
and language dictionaries as layout inputs.

## Transactions and undo

Every mutation uses one engine command path. A batch commits entirely or rolls
back exact inverses. A successful batch yields a revision, dirty set, anchor
transforms and undo token. Undo returns the inverse used for redo. A macro, paste
or compound format action is one entry; typing coalescing respects action/review
boundaries. OpenDoc's probe exercises undo/redo and failure after a preceding edit.
Imported preservation data belongs to the same document revision; incompatible
edits must invalidate it. Performance and layout invalidation need separate tests.

## Word-like API

Proposed objects: Document, per-view Selection, Range, Paragraph, Run, Table, Cell,
Style, Section and Comment. Reads return immutable projections or revision-bound
references; writes lower to commands. Enumeration order/invalidation are explicit.
`with-edit` groups changes. Familiar concepts do not imply full COM/VBA compatibility.

## Bookmark/field increment

The initial implemented semantic profile now includes revisioned bookmarks and
anchored REF/PAGEREF/PAGE/NUMPAGES definitions with pure evaluation. This does not
implement the richer run/story graph described above. See [API](API.md) and
[fields/objects](docs/FIELDS-AND-OBJECTS.md) for actual behavior, text boxes and
structural acceptance probes. Page contexts in tests are synthetic, not pagination.
