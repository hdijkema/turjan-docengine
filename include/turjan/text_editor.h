// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
#include <chrono>

namespace turjan {
// goal: Own a view-local tracked selection and reusable headless body-text commands.
// pre: Owner thread; body paragraph profile. Tables cannot be crossed by an edit.
// result: UTF-8/grapheme-safe replacement, paragraph/soft breaks and grouped typing.
// internals: Build one Document transaction from existing erase/join/split/insert
//            primitives; no private text buffer, GUI, clipboard or persistence.
class TextEditor {
public:
    explicit TextEditor(std::shared_ptr<Document> document);
    TextRange selection() const;
    void select(TextRange range); // Current body grapheme endpoints; breaks typing group.
    std::string selected_text() const; // Paragraph boundaries become LF; soft LF retained.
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
    void move_horizontal(int direction, bool extend = false);
    // goal: Move logically by a word/punctuation token, or extend the live range.
    // pre: direction is -1 or +1; body paragraph profile, owner thread.
    // result: Whole-grapheme endpoint, unchanged document/history. Collapses an
    //         existing selection toward motion unless extending. Stops at tables.
    // internals: utf8proc letter/mark/number/connector categories, internal
    //            apostrophes and Unicode spaces; skips blank paragraphs. This is
    //            basic lexical navigation, not locale/dictionary/UAX29 word breaking.
    void move_word(int direction, bool extend = false);
    void select_all();
    void break_group() noexcept;
    // FLTK compose replacement count is UTF-8 bytes, not graphemes. Only replace
    // a prefix of this editor's preceding composition at the same revision/caret.
    void compose(std::string_view text, std::size_t erase_bytes);
    void normalize_selection(); // Snap endpoints if external edits join graphemes.
private:
    void replace(TextRange range, std::string_view text, bool paragraphs, bool typing);
    std::shared_ptr<Document> document_;
    LiveRange selected_;
    std::uint64_t group_ = 0, last_revision_ = 0;
    std::chrono::steady_clock::time_point last_input_{};
    Position composition_end_{};
    std::size_t composition_bytes_ = 0;
};
} // namespace turjan
