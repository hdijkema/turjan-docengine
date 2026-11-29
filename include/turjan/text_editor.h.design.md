# Headless view-local editing API

TextEditor shares a Document and owns a transient tracked selection. Operations
run on the Document owner thread. The supported body paragraph profile provides
selection, whole-grapheme horizontal movement/deletion, plain text replacement,
paragraph breaks, LF soft breaks and grouped typing. It owns no alternate buffer,
clipboard, widget or save policy. External commands use the same transaction API.

select validates body grapheme endpoints and closes a typing group. insert converts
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
