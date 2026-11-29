# Canonical paragraph edit commands

ordered resolves endpoints through body story blocks and verifies UTF-8/grapheme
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
at a time in logical body-block order, skipping separators/empty paragraphs but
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
