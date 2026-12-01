# Character appearance and editing flow

Immutable CharacterStyle carries family/size/B/I plus none/single/double underline/
strike, 24-bit RGB text color/highlight and normal/super/sub position. automatic_color
means renderer ink for text and no fill for highlight. Optional definition/command
properties distinguish inheritance/keep from explicit none/auto. Invalid inputs
reject before publication.

A selected-text action -> TextEditor -> one Document edit -> canonical span splitting/
coalescing -> immutable snapshot/history -> layout Item/Segment -> retained PlacedRun
style/shift -> PageRenderer RGB/PDF. Caret stores local typing until insertion. Clear
uses each paragraph's base. Case converts selected styled pieces with Unicode simple
mapping, retaining styles and byte-width-adjusted endpoints in one command.

Exact HarfBuzz face/variation metrics supply underline/strike. Missing values use
em-relative fallbacks. Scripts use 65% size, -35% super/+20% sub offset: an explicit
initial policy, not qualified Word/font-specific script metrics. Highlights paint
before all line ink. Glyphs/decorations and ink damage share geometry. Selection
can override ink/fills without authoring. PDF retains original Unicode and subsets.

Remaining: independent paint-run kerning/ligatures (appearance currently segments
shaping), colored tabs/collapsed trailing spaces, elaborate underline/own-color,
caps/hidden/shadow/outline/relief, named character styles and full direct-property
precedence. No Word metric/locale/accessibility/DOCX parity is claimed. Host recovery
belongs outside the engine; Typelior appends bounded v5 appearance while retaining
legacy-only v1-v4 encoding.

Public structures require rebuilding static consumers against 0.4. Typelior owns
model/history/Unicode/recovery/output fixtures. Actual PDF matrices retain 14/9.1 pt
and opposing script baselines; independent Poppler mean RGB error is about 0.197/255.
See [API](../API.md), [layout](LAYOUT.md) and
[decision](../../FLTK/fltk-writer/docs/adr/051-character-appearance-font-group.md).

Case conversion uses an invertible sparse scalar-length map rather than erase/
insert. Bookmarks, fields, direct-span bounds and both old/late tracked ranges keep
their logical positions on forward, undo and redo, including UTF-8 growth/shrink.
ASCII needs just the identity map; only width-changing scalars add map records.
