# Canonical paragraph edit commands

ordered resolves endpoints through the owning story blocks and verifies UTF-8/grapheme
boundaries. Intervening tables reject. adjacent steps whole graphemes or one
paragraph boundary; it never relies on paragraph registry order.

replace validates the entire incoming text, normalizes line endings, and creates
one Document transaction from erase/join/insert/split primitives. Multi-paragraph
erase preserves the first paragraph's style and the last unselected suffix. Every
anchor/bookmark/field follows the existing primitive maps. Failed batches publish
nothing. The existing live selection is retained through commands so undo can
restore its exact original endpoints.

Typing from this editor within one second and without intervening document changes
uses a unique Document undo token. Select/navigation, structural breaks, paste and
other commands close the chain. Each keystroke still publishes its own revision.
compose additionally remembers its previous inserted byte span/end/revision;
stale replacement cannot delete text introduced by another view. Native marked-text
candidate UI and visual bidi navigation need separate platform qualification.
Typelior tests/model/editing.cpp and tests/viewport/editing.cpp exercise these paths.

token_kinds classifies each complete grapheme by its head's pinned utf8proc
category, then bridges word-internal apostrophes. word_position scans one paragraph
at a time in logical story-block order, skipping separators/empty paragraphs but
stopping at tables and document ends. It does not consult fonts, screen layout or
the process locale. move_word validates direction, normalizes transformed endpoints
and follows the same selection-collapse/extension policy as move_horizontal.
It creates no authored edit/history entry and remains usable while layout is
pending. Model tests cover accents/combining text, NBSP/tabs, punctuation and
apostrophes, paragraph selection/empty paragraphs, ZWJ graphemes, table barriers,
invalid direction, unchanged snapshot and independent view selection.

erase_word reuses token_kinds/word_position with cross_paragraphs=false, so deleting
a final word or indentation cannot silently consume a paragraph separator. At a
paragraph edge it uses adjacent instead to remove exactly one separator; table and
document barriers return the original endpoint. A nonempty selection is passed
unchanged to replace. It never calls select on the expanded deletion span: keeping
the original LiveRange registration preserves exact undo caret/selection metadata.
break_group runs even for no-op commands, which skip replace and publish nothing.
Typelior's separate word_delete scenario qualifies Unicode, topology/history,
bookmark/other-view transforms and boundary behavior without fonts or GUI.

## Story-local table commands

ordered resolves the first endpoint's paragraph_story and uses that story's block
list for both endpoints. Body and table_cell are the supported editing roles.
adjacent, word_position, replace and selected_text reuse those blocks, so existing
grapheme, paragraph, typing/history and reference rules apply inside each cell.
Cross-story ranges fail before mutation. select_all uses the current story.

insert_table composes split_paragraph, Edit::insert_table and per-cell set_style
in one draft. Its private LiveRange reposition enters the first cell while keeping
the original caret registration. move_cell reads canonical table.cells and parent
blocks; it only selects. remove_table delegates ownership deletion without replacing
the range. Model tables.cpp tests initial/late cell caret undo, cell hard breaks,
cross-cell rejection, row-major exits, recovery clones and invalid commands.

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

## Character query and command flow

character_format uses ordered range resolution and complete effective span
projections. Each optional common value seeds once and clears on disagreement,
never repopulating after a later match. insertion_style is copied before replacement;
select clears pending attributes and structural repositioning explicitly resets
them. A caret patch validates before replacing local typing_style_; selection
patches run through Edit::format_characters over each touched text interval.

replace formats its inserted pieces with the captured style, including composition
replacement and plain-text paste, in the same existing transaction/typing group.
Split/join/erase maps preserve suffix formatting, and an empty new paragraph gets
the typing font. Inserted cells inherit insertion character style and paragraph
layout without explicit page break. Independent editors do not share pending
attributes. Native/app undo clears pending state through the public host method.

## Managed styles, SDK 0.3

Enter-created paragraphs follow the source definition next reference; zero retains style. Existing surviving direct spans are kept. Default insertion attributes switch to the next font unless explicitly pending. Empty paragraphs only become direct when their insertion font actually differs. Primitive table splits do not invoke next; new cells retain origin definition links.

## Character appearance, SDK 0.4

Aggregate appearance independently; mixed never becomes false/default. Complete
typing copies retain appearance. Clear resolves paragraph bases in one atomic edit.
Case delegates each selected paragraph to Edit::change_case; canonical invertible
maps preserve span, bookmark, field and tracked-selection positions before observers. No normalization/locale
or implicit Unicode replacement for superscript/subscript occurs.

## Font tab and effect delivery (2026-12-01)

character_format includes underline color and each effect in the same common-value
aggregation as font/color. A mixed value stays absent; caret typing remains view-local
until insertion. Clear returns to complete paragraph bases, including the new flags.

## Book typography, SDK 0.6

character_format aggregates all five typography properties independently over selected runs; disagreement remains absent. Caret typing uses the complete patch without authoring a revision until insertion. Model and cross-window native typing tests cover this path.

See [complete contract](../docs/BOOK-TYPOGRAPHY.md).

## Band deletion

remove_table_band resolves the selected cell story and owner table, derives its
row/column index and invokes one canonical Edit removal. break_group closes
composition/typing; successful removal clears pending typing overrides. Edit's
maps collapse deleted endpoints and exact history restores them in all views.

## Structural tables, SDK 0.10 (2026-12-04)

Structural selection participates in character aggregation, formatting, content deletion, typing/paste replacement and band commands. Clear/insert is one transaction; selected bands are removed descending in one transaction. Explicit text selection clears structural mode. remove_table preserves inactive anchors for owner Undo, whereas typing clears mode after success. No rich TSV-to-grid paste is claimed.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

Band command coordinates and the new-cell caret resolve through shared
logical cell queries. Sequential Tab traversal still walks the unique story order.
This removes local rectangular index formulas but does not implement merged cells.

Tab resolves a direct paragraph when a destination cell starts with a nested table;
it never uses a nested table ID as a text paragraph. Nested-cell Select All first
selects the whole cell structurally, and the next invocation expands to its table.
These paths are covered by the B.1 model fixture alongside skipping covered units.

## Mixed text/table command routing

select first offers table-crossing ranges to block_selection.cpp. Ordinary text
still uses ordered's story/grapheme checks. Structural copy/paragraph enumeration
and character state/format/case include owned cell paragraphs and clip boundary
paragraph bytes. Replacement validates all input before an Edit, calls
replace_blocks, inserts through ordinary paragraph/style primitives and collapses
the retained caret after commit. Delete/word-delete route through replacement;
arrow movement collapses/extends scope without authoring text. UTF-8 rejection
keeps source and active selection. Grid workflows retain their separate policy.


## Single-level lists (2026-12-09)

Enter inherits the existing counter rather than applying a next named style that would clear list indentation. Enter on an empty item exits in one history step without an extra paragraph. Backspace at a collapsed item start unbinds numbering before ordinary paragraph joining. These local editor rules use the same Edit primitives as host commands.


## Explicit ligature policy (2026-12-09)

character_format aggregates ligature policy alongside the existing font properties. A caret reports insertion mode; equal selected modes stay present and mixed values become absent. Ordinary typing, split/join and history reuse complete CharacterFormatPatch copies.

## Atomic inline note references (2026-12-09)

Ordered selection, character/word movement and normalization use canonical
editing_boundaries so owned note references have two distinct caret sides even
beside Prepend/Extend characters. Backspace/Delete/replacement reuse Edit::erase,
which owns note deletion. Raw selected_text retains U+FFFC only; plain paste creates
literal text, never an unowned cloned note. Note-content editor contexts remain
unsupported; only Edit primitives can edit the separately owned note body yet.

## Note policy/appearance increment (2026-12-09)

SDK 0.29 / writer 0.11 include canonical note settings and derived reference labels.
The core notes API owns source-order decimal/Roman counts and revision-bound page
contexts. Reference appearance uses ordinary spans; new marks are superscript and
TextEditor skips managed marks when inheriting ordinary typing/replacement style.
DOCX maps effective globals/single-section policy, with explicit unsupported values
and unchanged actual-note admission. Conditional recovery v29 stores nondefault
policy; earlier profiles remain readable. See notes.h/cpp and docx_notes.cpp designs,
ADR 105 and Typelior's ROADMAP/QUALITY. No new runtime dependency/widget is added.

insertion_style skips a managed reference immediately before/at the insertion
boundary and adjacent reference chains, choosing surrounding ordinary text or the
paragraph default. An explicit pending typing style still wins. Selected-reference
format queries retain the marker's own superscript/style; replacement does not leak
its special appearance into new prose. Literal U+FFFC retains ordinary behavior.

Mixed structural selections resolve their first paragraph/interval before this
same inheritance path. Ctrl+A spanning a leading reference and a table must not
return early with marker superscript; selected-format inspection remains separate.

## Owned note editing contexts (2026-12-10)

ordered now admits footnote/endnote paragraph stories as independent text contexts.
The ordinary selection, formatting, split/join, deletion, history and live-range
paths remain shared. Text ranges still cannot cross story owners or tables. This
enables native note-body hits without flattening note content into body text.


## Default headers and inline pictures (SDK 0.33)

Header paragraphs are an independently editable text context. Existing story-local ranges, Enter, erase, Undo and Select All apply; body Select All remains scoped to the body.

Qualification is owned by Typelior: independent OPC fixtures, header/image layout and recovery contracts, two-window native input, and the actual host DOCX workflow. The consolidated roadmap and QUALITY record the executed evidence and remaining limits.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Owned text-box stories are admitted for the same story-local text selection/edit commands as body/cells/notes/headers. Source ranges cannot cross independent frame/header ownership.


## Book compatibility increment (Windows profile qualified)

Footer stories use the same local selection/typing boundary as headers, notes and text boxes. Body/document Select All remains independent; ordinary Undo retains section and field ownership.

## Immediate typing increment (SDK 0.41)

Single-paragraph replacements without object atoms or structural input use Document::replace_inline with the same effective insertion style, grouping and range transforms. Multi-paragraph, grid and block operations retain the generic transaction. Deleting line breaks may change layout and therefore uses layout fallback even though canonical topology is unchanged.


## Immediate input refinement (SDK 0.41)

Ordered text ranges use immutable paragraph-to-story-block offsets on sealed states. Copied unsealed foreign candidates retain the validation/linear fallback.
