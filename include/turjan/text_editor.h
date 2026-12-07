// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
#include <chrono>

namespace turjan {
enum class TableSelectionKind { cells, rows, columns, table };
struct TableCellRange {
    ObjectId table;
    std::size_t row, column, rows, columns;
    TableSelectionKind kind;
    bool operator==(const TableCellRange&) const = default;
};
// goal: Own a view-local tracked selection and headless body/cell text commands.
// pre: Owner thread; text ranges stay within one body/cell story. Structural
//      selections identify a rectangle of stories owned by one table.
// result: UTF-8/grapheme-safe replacement, paragraph/soft breaks and grouped typing.
// internals: Build one Document transaction from existing erase/join/split/insert
//            primitives; no private text buffer, GUI, clipboard or persistence.
class TextEditor {
public:
    explicit TextEditor(std::shared_ptr<Document> document);
    TextRange selection() const;
    // Whole main-story selection includes every owned nested cell, but not
    // header/note stories. It is view-local; ordinary select() cancels it.
    void select_document();
    std::optional<BlockSelection> block_selection() const;
    // Mixed selections resolve to their common owning story. Otherwise returns
    // the text caret's story; this does not change rectangular grid scope.
    StoryId selection_story() const;
    // Structural selection uses two collapsed tracked anchors, not a cross-story
    // TextRange. IDs survive edits/history; missing owner yields no active grid.
    void select_cells(ObjectId table, StoryId first, StoryId last, TableSelectionKind kind=TableSelectionKind::cells);
    void select_table(TableSelectionKind kind); // Expand the current cell to row/column/table.
    std::optional<TableCellRange> table_selection() const;
    // Unique root cell owners in grid order; empty without a structural selection.
    // Returned IDs are values, valid in the current snapshot. Nested owners are
    // excluded so property dialogs can apply one revision-checked atomic edit.
    std::vector<StoryId> selected_cell_stories() const;
    void clear_table_selection() noexcept;
    std::vector<ParagraphId> selected_paragraphs() const; // Recursive grid text, otherwise ordinary text range.
    // Current structural rectangle (or current cell); merges preserve tracked anchors.
    void merge_cells();
    void split_cell(std::size_t rows,std::size_t columns); // Exactly one selected owner; content stays top-left.
    // Current selected row/caret begins the lower table; first row/crossing span
    // rejects. Join consumes the compatible next table. Both are one history edit
    // with tracked cell/text anchors, including independent editor windows.
    ObjectId split_table();
    void join_table();
    // Selected logical rows, otherwise every row covered by the caret cell.
    // No cell/paragraph identity changes; one edit, absent query means mixed/outside.
    void set_row_height(TableRowHeight height);
    std::optional<TableRowHeight> row_height() const;
    // Selected unique root cells or caret cell; one edit, nested properties independent.
    // Query returns nullopt for mixed values or a caret outside table cells.
    void align_cells_vertically(CellVerticalAlignment alignment);
    std::optional<CellVerticalAlignment> cell_vertical_alignment() const;
    void select(TextRange range); // Grapheme endpoints in one body/cell story; breaks typing group.
    std::string selected_text() const; // Text: LF boundaries; structural cells: quoted TSV.
    void insert(std::string_view text, bool typing = false); // CRLF/CR -> paragraph breaks.
    void soft_break();
    void erase_backward();
    void erase_forward();
    // goal: Delete one logical word segment (-1 backward, +1 forward), or exactly
    //       the existing selection, as one undoable edit.
    // pre: Owner thread, body paragraph profile; direction is -1 or +1.
    // result: Whole graphemes; word deletion stays in its paragraph. At an edge,
    //         joins one adjacent paragraph. Tables/document edges are no-ops.
    // internals: Reuse word_position classification and replace's atomic primitive
    //            maps; retain the live caret registration for exact undo. No-op
    //            closes typing/composition without publishing a revision/history.
    void erase_word(int direction);
    // Insert a body/nested cell table at a collapsed caret, splitting its paragraph atomically.
    // Dimensions are 1..64, at most 4096 cells. Cells inherit paragraph layout and insertion character style
    // without page-break-before. Selects the first cell; undo restores original caret.
    // Nonempty selections and nesting above 16 table levels reject without publication.
    ObjectId insert_table(std::size_t rows, std::size_t columns);
    // Tab order is row-major. First/last cells exit to the adjacent parent paragraph;
    // no automatic row creation. Returns false outside cells or at a missing exit.
    bool move_cell(int direction);
    // Remove the table owning the current cell, with atomic undo of content/caret.
    // Outside a cell throws; nested ownership is removed by existing topology maps.
    void remove_table();
    // Insert next to the current cell and enter the new row/column at the same
    // column/row. Keeps registration identity: undo restores the original selection.
    // Requires a cell selection; after=false inserts above/left, true below/right.
    void insert_table_row(bool after);
    void insert_table_column(bool after);
    // Remove the current cell's row/column, including nested content. Requires a
    // cell selection; maps each view to a surviving neighbor with exact undo.
    // Last-band removal removes the current table and exits to its parent story.
    void remove_table_row();
    void remove_table_column();
    void move_horizontal(int direction, bool extend = false);
    // goal: Move logically by a word/punctuation token, or extend the live range.
    // pre: direction is -1 or +1; body/cell paragraph profile, owner thread.
    // result: Whole-grapheme endpoint, unchanged document/history. Collapses an
    //         existing selection toward motion unless extending. Stops at tables.
    // internals: utf8proc letter/mark/number/connector categories, internal
    //            apostrophes and Unicode spaces; skips blank paragraphs. This is
    //            basic lexical navigation, not locale/dictionary/UAX29 word breaking.
    void move_word(int direction, bool extend = false);
    void select_all();
    void break_group() noexcept;
    // Selected graphemes format atomically; a caret changes only view-local typing
    // attributes until insertion. Local selection movement clears that override.
    void format_characters(const CharacterFormatPatch& patch);
    // Remove direct character overrides in one history entry, resolving each
    // paragraph's own style. A caret changes only its local typing attributes.
    void clear_character_formatting();
    // Locale-independent Unicode simple case mapping of selected text. Preserves
    // effective span styles in one history entry; caret is a no-op. No normalization,
    // multi-scalar expansions, sentence/title casing or locale tailoring is implied.
    void change_case(CaseChange change);
    CharacterFormatState character_format() const; // Absent means mixed, not a default.
    CharacterStyle insertion_style() const; // Owned effective first-selected/caret typing style.
    void clear_typing_format() noexcept { typing_style_.reset(); }
    // FLTK compose replacement count is UTF-8 bytes, not graphemes. Only replace
    // a prefix of this editor's preceding composition at the same revision/caret.
    void compose(std::string_view text, std::size_t erase_bytes);
    void normalize_selection(); // Snap endpoints if external edits join graphemes.
private:
    void insert_table_band(bool row, bool after);
    void remove_table_band(bool row);
    std::string selected_table_text() const;
    struct CellAnchors { ObjectId table; LiveRange first, last; TableSelectionKind kind; };
    std::optional<CellAnchors> cells_;
    struct BlockAnchors { LiveRange first,last; bool entire; ParagraphId sentinel; };
    std::optional<BlockAnchors> blocks_;
    bool select_blocks(TextRange range);
    Position replace_blocks(Edit& edit);
    std::pair<std::size_t,std::size_t> selected_interval(ParagraphId id) const;
    std::string selected_document_text() const;
    void replace(TextRange range, std::string_view text, bool paragraphs, bool typing);
    std::shared_ptr<Document> document_;
    LiveRange selected_;
    std::uint64_t group_ = 0, last_revision_ = 0;
    std::chrono::steady_clock::time_point last_input_{};
    Position composition_end_{};
    std::size_t composition_bytes_ = 0;
    std::optional<CharacterStyle> typing_style_;
};
} // namespace turjan
