# Paragraph pagination, SDK 0.8

Turjan owns page flow; the FLTK view and PDF renderer consume the same immutable
line/page/caret geometry. Typelior owns optional selection patches, dialogs and
checkpoint persistence. No second paragraph model or GUI dependency is introduced.

## Authored API

ParagraphLayout adds keep_with_next, keep_lines and widow_control. All default
false, preserving earlier documents and their geometry. ParagraphLayoutPatch adds
optional counterparts: absent inherits, false explicitly disables, true enables.
Named-style resolution, direct whole-layout provenance, equality, immutable
snapshots, paragraph splitting and atomic history use the existing core paths.
Rebuild static consumers against SDK 0.8 because public structures grew.

## Flow and priorities

- An explicit page-break-before takes precedence over a preceding keep chain.
- Keep-lines moves a paragraph that fits a fresh page before splitting it.
- Widow control asks for at least two lines on each side of a split. A three-line
  paragraph therefore stays together when a page can contain it.
- Keep-with-next reserves the next paragraph's first line (two with widow
  control), or the whole next paragraph when keep-lines is enabled. Consecutive
  keeps form a chain; if its required prefix fits a page, move it as a group.
- Oversized chains may split a paragraph while keeping its final feasible
  fragment with the next paragraph. Feasible keep-lines/widow constraints take
  precedence when combining all requests would be impossible.
- Impossible minima, oversized paragraphs and individual oversized lines must
  still progress. Oversized lines retain the existing vertical-overflow issue.
  A fresh page does not repeatedly defer the same content.
- Before/after spacing participates in group measurements. Ordinary page
  overflow retains the earlier leading-space suppression behavior.
- Tables retain the existing intact outer-row policy and oversized-row rejection.
  A preceding body paragraph can stay with the first row. Cell paragraph flags
  are retained; all their lines already occupy one indivisible row/page. Flags
  do not link across independent cell stories or introduce row splitting.

Look-ahead shapes each body paragraph/table once, retaining canonical glyph and
caret boxes, and releases consumed measurement entries. The initial full-layout
profile remains full reflow; incremental layout and large-book performance gates
are still open. No Word equivalence is claimed from these engine contracts.

## Host and verification

Typelior Text flow uses existing tri-state controls and one private draft. OK
publishes a single reversible paragraph command; Cancel publishes nothing.
Conditional checkpoint v9 stores all resolved flags and optional style flags,
including explicit false. Legacy-only documents retain exact v1-v8 encoding;
SQLite schema and recovery transactions are unchanged. Earlier applications
reject an unsupported v9 payload rather than silently dropping the properties.

Typelior owns pinned-font layout/PDF, inheritance/mixed/history, recovery and
native dialog fixtures. The engine retains minimal snapshot/split and installed
public-header/link contracts. Synthetic cases establish our stated policy, not
general Microsoft Word compatibility. The dedicated initial comparison is recorded
below; broader Word equivalence remains unqualified.

## Word reference evidence (2026-12-03)

The dedicated seven-case Word 16.0.20625 campaign now matches the engine
paragraph page boundaries across fifteen produced PDF pages. Typelior retains
a reviewed baseline and an offline regression check. This completes the initial
reference capture gate; exact glyph geometry, broader paragraph/table behavior
and general DOCX/Word equivalence remain open. See Typelior tests/reference/README.md.
