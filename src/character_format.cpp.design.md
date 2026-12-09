# Canonical character spans and edit maps

This core-only module overlays sparse resolved CharacterSpan values on paragraph
character defaults. character_style_at binary-searches the sorted overrides and lends the effective style for a byte (end
uses the preceding byte); character_spans returns an owned complete projection.
Uncovered text uses defaults. Spans are sorted, nonoverlapping, nonempty scalar-
aligned UTF-8 intervals; adjacent equal values coalesce and values equal to the
paragraph default are omitted. These are resolved font values, not linked styles
or per-property inheritance/provenance masks. Span presence means a direct override
of the complete character group. A default-equal direct choice is not retained as
future stylesheet metadata in this initial profile.

apply_character_patch changes only present family/size/B/I properties and validates
positive size, nonempty family and UTF-8. format_characters splits touched intervals
into prefix/changed/suffix pieces, coalesces them and replaces the paragraph only
if its vector changed. It does not edit bytes, allocate identities or move anchors.
The enclosing Document edit owns rollback, revision and one history entry across
multiple paragraphs. clear_character_styles explicitly restores paragraph defaults;
Typelior presets call it in the same transaction as set_style.

Private detail maps serve document.cpp. slice creates relative coordinates while
preserving effective values under a specified destination default. insert inherits
the preceding scalar, or following/default at position zero, then shifts suffix
spans. erase closes a deleted interval and coalesces surviving pieces. split uses
two slices; join translates the right paragraph's defaults into explicit overrides
under the left default. set_style removes newly redundant values. No mutable span
object is shared with a published snapshot. Import rejects malformed ranges/order,
invalid styles, redundant values and noncoalesced adjacent spans.

All commands require the Document owner thread. Queries on retained immutable
paragraphs are read-only and can be used by workers. Style references expire with
their owning paragraph/snapshot; vector projections own their values. UI TextEditor
requires grapheme-aligned selections; lower-level Edit primitives remain scalar-
aligned. Layout resolves a whole grapheme using its first scalar's effective style,
so a low-level boundary inside a newly joined grapheme cannot split font fallback.

Synthetic core-consumer tests live in Typelior/tests/model/characters.cpp, including
word/letter patches, mixed values, pending typing, Unicode, split/join/delete,
foreign paragraph defaults, table cells, atomic history and malformed checkpoint
rejection. Layout/PDF/native/recovery qualification also belongs to Typelior. No
FLTK, storage, font lookup, cascading stylesheet or performance cache belongs here.

## Character appearance, SDK 0.4

Patch overlay validates every appearance property. Complete projection supports
typing/replacement/clear/case. Existing slice/coalesce logic compares complete styles,
preserving appearance through editing and canonical import.

## Font tab and effect delivery (2026-12-01)

apply_character_patch overlays all new optional effects and validates the effective
result. character_patch copies every property, including explicit false, so typing,
replacement, split/join and history do not lose the new effects. Existing canonical span
compaction uses complete equality.

## Book typography, SDK 0.6

apply_character_patch overlays and validates all five typography properties. character_patch returns every resolved value, including explicit defaults, so pending typing, splits, inheritance and clear/history cannot omit them.

See [complete contract](../docs/BOOK-TYPOGRAPHY.md).


## Explicit ligature policy (2026-12-09)

apply_character_patch copies present ligature policy, including explicit zero. character_patch includes the resolved mode in complete typing/replacement copies. Existing span compaction/equality and UTF-8 projections therefore retain policies automatically.
