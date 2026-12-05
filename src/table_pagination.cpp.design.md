# Per-cell row continuation implementation

The module consumes already shaped measured rows; it does not discover fonts,
reshape text, mutate document history or perform GUI/IO work. CellFlow borrows
source LineBox pointers and owns one cursor plus margins. flows builds those
lists by canonical story owner. origin/extent project an unconsumed whole-line
prefix into fragment coordinates, repeat margins and retain paragraph spacing.

legal_break checks paragraph keep-lines and widow constraints. prefix chooses
the largest fitting legal whole-line prefix; an impossible preference relaxes
only on a fresh body. start_height finds the earliest possible prefix per cell;
the largest requirement is shared by header/lookahead and actual pagination.
can_split_row gates exact/header/vertical-span/nested/rotated/alignment/chain
profiles so no unsupported constraint is silently discarded.

split_row advances each cell independently. Nonfinal pieces fill the data body;
final pieces use content/minimum height. Exhausted cells emit empty caret geometry
without glyph runs. All pieces retain stable source IDs/bytes plus continuation
flags and unfragmented source height. Cancellation is checked during prefix
search and emission; a line that cannot fit fails rather than looping.

See TABLE-ROW-CONTINUATIONS.md and Typelior tests/layout/row_fragments.cpp for
source conservation, PDF/input/selection and explicit scope limits.

Paragraph first/end indexes, complete height and keep/widow flags are cached once
per measured cell. Candidate break checks therefore remain constant-time rather
than rescanning a thousand-line paragraph for every candidate on every page.

## Cell paragraph links (SDK 0.18.1)

Keep-with-next no longer excludes a direct-paragraph row. ParagraphFlow caches
link flags and endpoints; link_paragraphs reserves feasible chains/successor starts
or a feasible long-paragraph tail. A difference array produces constant-time break
barrier lookups. prefix relaxes links before keep-lines/widow preferences on a
fresh data body when keeping everything is impossible. A terminal link is inert.
row_start_height shares those decisions with header/body lookahead. Existing
source IDs, bytes, ABI and recovery profiles are unchanged. See
engine docs/TABLE-ROW-CONTINUATIONS.md and writer ADR 083 for the exact contract.
