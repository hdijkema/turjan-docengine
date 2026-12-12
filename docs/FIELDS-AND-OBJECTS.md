# Bookmarks, fields and structured objects

## Implemented semantic foundation

DocumentState now owns revisioned Bookmark and Field vectors alongside paragraphs
and page inputs. These are authored semantic objects, unlike transient LiveRange
selections. Edit adds/removes them atomically; text mutations transform their
anchors using the same elementary maps as view ranges. Undo/redo restores exact
metadata with the snapshot. No disk serialization exists yet.

IDs share the document-local monotonic object allocator with paragraphs. They are
never recycled on rollback/undo. Bookmark labels are unique exact UTF-8 bytes,
single-line and case-sensitive. They are not claimed to implement Word's naming
restrictions; import/export must preserve/map names explicitly. Fields target IDs,
so deleting a bookmark and reusing its name cannot accidentally reconnect a REF.
Deleting covered text collapses bookmark endpoints. Field anchors also move/
collapse, while explicit remove_field deletes the semantic object. Automatic
deletion rules for inline object selections require the later run/caret model.

The first fields are plain authored-text REF and layout-dependent PAGEREF, PAGE,
NUMPAGES. They are anchored objects, not text marker bytes. This is an initial
semantic profile: inline spacing/caret slots, rich results, field-code import and
UI insertion dialogs are not implemented. REF does not recursively expand fields.
Field evaluation never rewrites authored text or enters undo history.

## Pagination and field convergence

The layout result supplies total physical page count, per-occurrence displayed
page number and bookmark page mappings, bound to document revision and a qualified
font/profile input. Physical index and displayed number differ: sections can restart
numbering. A header/footer PAGE field needs a separate occurrence on every page.
Missing layout/targets have distinct statuses; stale layout is rejected.

Later pagination must account for the width of generated results. NUMPAGES/TOC/
cross references can change wrapping and page count. Repeat layout until its
continuation/field results stabilize, with an explicit convergence limit and
diagnostic rather than an endless rewrite/revision cycle. Field values are computed
layout data; explicit user replacement by plain text is a separate undoable command.

Planned extensions include SECTIONPAGES, section-aware Arabic/Roman/alphabetic
formats, sequences/captions, heading/list numbers, TOC/index/cross-references,
document properties and host-supplied dates/data. No ambient clock/network or
arbitrary imported field code runs as a side effect of drawing. Rich/nested fields
need a dependency graph and cycle diagnostics before evaluation is extended.

## Text boxes and other stories: canonical topology implemented, layout pending

Text boxes are required editable objects with their own story, not flattened labels.
The completed research prototype establishes the need for shared snapshot/history authority for
body, headers/footers, notes, table-cell content and text-box stories. Canonical
body/cell/box/note topology is now implemented; header variants and rich-object
layout remain open. The paragraph vector is a registry, with story blocks owning order.

| Object | Further structure/layout behavior to qualify beyond the initial model |
| --- | --- |
| Table | Rows/cells/spans, cell block content; identity and text ranges survive row/cell edits |
| Floating image/shape | Stable content anchor, dimensions, position reference, wrap policy/side, contour and z-order |
| Text box | Own editable story, internal margins, vertical alignment, dimensions, rotation, position/wrap/z-order |
| Linked text boxes | Flow chain with explicit overflow and cycle detection; one story must not be duplicated per box |
| Footnote/endnote | Reference in parent story, separate note content, numbering and placement policy |
| Header/footer | Section variants and repeated page occurrences; PAGE values differ without cloning authored story |
| Review/bookmark | Logical ranges across blocks/stories, deletion behavior, authorship and exact undo |
| Fields in text boxes | Field belongs to the box story; page values use the page where that box occurrence is laid out |

The [Typelior probe](../../FLTK/typelior/poc/structure/README.md) now passes against the
installed core, including a negative sidecar/undo case. [ADR-027](../../FLTK/fltk-writer/docs/adr/027-canonical-stories-and-blocks.md)
requires topology in canonical DocumentState before editor integration. The probe
contains IDs/relationships without copied text; it is not a production graph API.
Spans, wrapping, note placement, rich review metadata and editable layout remain
unimplemented. The table above includes subsequent qualification beyond the small
probe. No parallel application model or text sentinels may replace engine structure.

## Phase 3.1 canonical implementation update

The ownership boundary above is now realized in core DocumentState. Stories own
ordered paragraph/table blocks; table cells, linked frames, notes and anchored
image geometry share text/history. See [STORIES.md](STORIES.md) for structural
edits, explicit plain-REF table limits, deletion and exact undo. The research probe
remains historical evidence; real canonical scenarios now live in Typelior tests/model.
Wrapping, object layout, rich review and the extended table above remain future work.


Scientific documents reuse typed engine MathNode boxes and offline linked-image geometry. docx_fonts owns standard font-alternative metadata, the host FontCatalog owns actual OS choice, and conditional checkpoint v36 retains it. No widget-specific formula/XML logic is added. See writer ADR 114 and the consolidated ROADMAP/QUALITY for scope and measured acceptance.
