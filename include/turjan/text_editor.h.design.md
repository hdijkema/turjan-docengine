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
