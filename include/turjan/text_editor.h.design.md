# Headless view-local editing API

TextEditor shares a Document and owns a transient tracked selection. Operations
run on the Document owner thread. The supported body/table-cell paragraph profile provides
selection, whole-grapheme horizontal movement/deletion, plain text replacement,
paragraph breaks, LF soft breaks and grouped typing. It owns no alternate buffer,
clipboard, widget or save policy. External commands use the same transaction API.

select validates same-story grapheme endpoints and closes a typing group. insert converts
CRLF/CR to paragraph boundaries while soft_break inserts an LF within a paragraph.
Plain selected_text uses LF for paragraph boundaries and preserves whitespace;
plain clipboard interchange cannot distinguish a soft LF from a hard boundary.
Edits spanning tables reject before publication rather than deleting hidden cells.

compose accepts UTF-8 byte replacement counts only at its own previous composition
endpoint and revision; intervening view edits reject stale replacement. It may
replace scalar-aligned text inside a grapheme under construction. normalize_selection
snaps externally transformed endpoints only when necessary, preserving tracked
identity for ordinary undo. No visual bidi movement, OS IME UI or storage is in this API.

move_word(-1/+1, extend) provides basic logical token movement over complete
graphemes. Letter/mark/number/connector groups are words; internal straight/curly
apostrophes join words, Unicode separators/TAB/LF are space, other graphemes form
punctuation/symbol groups. Forward motion skips the current token and following
space to the next start; backward motion skips preceding space then finds the
preceding token start. Paragraph separators/empty paragraphs count as space, but
tables are barriers. Nonextended existing selections first collapse toward motion.
Movement changes only this tracked range and closes typing/composition; invalid
directions reject before changing it. This is not full UAX29/dictionary word
segmentation; unspaced CJK/Thai runs are not linguistically segmented.

erase_word(-1/+1) deletes an existing selection exactly, or extends a caret to
one lexical endpoint within the current paragraph. It deliberately differs from
movement: within a paragraph it stops at that paragraph's edge, and at an edge it
joins only one directly adjacent paragraph without deleting its words. A table
or document boundary is a no-op. Each actual deletion uses one atomic transaction,
with original tracked caret/selection identity retained for exact undo/redo and
reference transforms. No-op closes typing/composition without publishing a revision
or history entry. Invalid direction rejects before normalization or grouping changes.

## Initial editable tables

Text commands now accept body paragraphs or paragraphs in one table-cell story.
Endpoints must share a story; intervening table blocks and cross-cell text ranges
reject. Select-all inside a plain cell selects that cell's text, not other cells;
parent-cell text selection across a nested table still rejects.

insert_table(rows, columns) requires a collapsed body/cell caret and dimensions 1..64.
It splits the body/cell caret paragraph, inserts a row-major table before the suffix,
inherits the paragraph style without page-break-before and enters the first cell.
The entire operation is one undo step. Both parent prefix/suffix paragraphs remain.
Nested insertion is supported within the 16-level limit; nonempty selection rejects.

move_cell(-1/+1) navigates row-major without editing. At an outer edge it exits to
the immediately adjacent parent paragraph, if present; it does not create rows.
remove_table requires a cell caret and removes that owning table atomically;
undo restores its content and registered selections. Normal navigation replaces
the view's selection registration; structural commands retain it for exact undo.
There is no table-wide text selection or rich table clipboard projection yet.

## Row/column authoring commands

insert_table_row(after) and insert_table_column(after) require a current cell story.
They resolve its row/column from canonical membership, issue one primitive band
insertion and enter the corresponding new cell at offset zero. false means above/
left; true below/right. Private LiveRange reposition retains original selection
registration, so undo restores its exact endpoints instead of a new-cell fallback.
Typing groups close before the structural command. A selection inside a cell is
allowed; no selected text is deleted. Other views/bookmarks retain stable identities.
Model tests cover middle/end insertion, surviving IDs, late-caret fallback, exact
undo, checkpoint import, invalid indices and the 64-column limit.

## Nested table authoring

insert_table now accepts a collapsed body or cell caret. It counts table-cell
ancestors before mutation and rejects a seventeenth table level. The ordinary
split/table/style transaction targets range.story instead of always body_story.
It enters the first inner cell through the same LiveRange registration, so undo
restores the original parent paragraph/caret. A nonempty text selection still
rejects; no implicit selected-text replacement or flattening is introduced.

move_cell already resolves the current owning table and adjacent parent blocks:
inner first/last Tab exits now return to the parent cell prefix/suffix. Row/column
commands and remove_table target the inner owner; parent topology survives. Model
tests cover inner text/growth/delete/undo, parent exits and 16-level rejection.
Cross-story text selection and plain selection across an intervening table remain
unsupported, including parent-cell select-all across its nested table.

## Selected characters and view-local typing

format_characters applies family/size/B/I patches over selected graphemes in one
body/cell story, with one atomic history entry across paragraphs. A collapsed caret
changes only this editor's typing_style_ until input is authored. character_format
returns effective/mixed values over actual selected spans, or fully resolved caret
values. insertion_style returns an owned first-selected style; caret context uses
the preceding scalar, or following/default at zero. Explicit local select/movement
clears the override, as do clear_typing_format and structural caret repositioning.
Pending state is not a document revision, a shared property or serialized state.
Hosts clear it for undo/redo and paragraph-preset choices.

Replacement captures insertion style before deletion, maps surviving spans and
formats only inserted bytes in the same transaction/group. New empty paragraphs
retain that font for subsequent typing; existing suffix text keeps its styles.
Table creation inherits paragraph layout plus current insertion font. Core queries
and commands stay GUI/storage independent. Paragraph-mark-specific formatting,
cascading styles, richer character properties and a dedicated pending-font caret
height are not modeled: before input the view uses current line geometry.

## Managed styles, SDK 0.3

Paragraph insertion honors a linked definition next style; soft breaks and low-level structural splits do not. New cells retain definition identity as well as resolved paragraph inputs.

## Character appearance, SDK 0.4

Clear resolves each paragraph base in one command; caret changes only typing.
Case conversion uses selected-text Unicode simple upper/lower/toggle mapping,
preserving styles and adjusted UTF-8 endpoints in one history entry. Caret is a
no-op. Locale tailoring, expansions and title/sentence policy are outside scope.

Case conversion delegates to canonical Edit::change_case and keeps the existing
LiveRange identity. Bookmarks, fields and tracked selections retain logical scalar
positions across UTF-8 growth/shrink and inverse history; no delete/insert collapse
or temporary replacement selection is used.

## Current-cell band deletion

remove_table_row/column require a cell selection and remove the band of its owning
(table possibly nested) cell. Body context rejects. Canonical removal maps retain
all live selection registrations; no new range replaces the old one. Last-band
removal exits to the parent. One command is one history entry; typing overrides
reset after successful removal. No view, font, clipboard or storage policy enters.

## Structural tables, SDK 0.10 (2026-12-04)

TableSelectionKind/TableCellRange expose view-local structural selection without cross-story TextRanges. select_cells validates owner/membership, select_table expands a current cell, clear_table_selection leaves the caret, and selected_paragraphs recursively supplies formatting targets. Selection/TSV/clear/replacement/history contracts and limits are in ../../docs/TABLE-SELECTION.md. Public TextEditor layout changes require SDK 0.10 consumer rebuilds.

## Spanning cells, SDK 0.11 (2026-12-04)

merge_cells acts on a structural rectangle/current owner; split_cell requires one owner. Tracked paragraph anchors survive content movement and snapshot Undo. Selection includes complete intersecting spans and copied TSV emits content once at its anchor.

## B.2 (2026-12-04)

Add current-row split_table and current-table join_table. Tracked grid endpoints resolve current owner rather than freezing table identity; incompatible cross-table endpoints remain inactive until history reunites them.

Qualification lives in Typelior: table_topology.cpp, SQLite reopening, native shared views and table layout/PDF cases.

## Vertical cell alignment (2026-12-04)

align_cells_vertically applies to unique selected root owners or the caret cell; cell_vertical_alignment returns absent for mixed values or a non-cell caret. selected_cell_stories returns copied IDs of the structural selection only, in grid order, excluding nested owners. Property dialogs use this read-only query to combine cell/table changes in one revision-checked transaction.

## Row heights (2026-12-04)

set_row_height formats selected logical rows, otherwise all rows covered by the caret cell. row_height reads current shared state and returns absent for mixed/outside scope. Nested rows remain independent; existing history restores selection and row properties.

## SDK 0.22 mixed block scope

select_document chooses the complete main story. select(TextRange) can additionally
select a contiguous interval crossing tables via independently tracked endpoints;
ordinary LiveRange registrations still never cross stories. block_selection()
returns current ordered story/block bounds and exact paragraph boundary bytes.
Boundary tables close over whole owner cells. selection() retains pointer direction;
selection_story() identifies the common structural story, not a nested endpoint.

Selected text, selected_paragraphs, character state/format/case and replacement use
this same scope. Grid selection stays separate. Explicit placement clears block
scope. Header/note contents are not part of whole-body selection. State is view-local,
not recovery data. Rebuild all C++ consumers after TextEditor growth (SDK 0.22,
writer 0.3). See block_selection.cpp.design.md for history/failure policy.
