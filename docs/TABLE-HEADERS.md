# Repeating table headers, SDK 0.16

A header is a prefix of zero to `table.rows` logical source rows. Zero disables
repetition. Header styling (`TableProperties::header_row`) remains independent:
a repeated row can use ordinary appearance, and an appearance-only header need
not repeat. With a nonzero prefix, the style's header shading covers that prefix.

```cpp
document.edit("Repeat first two rows", [&](turjan::Edit& edit) {
    edit.set_table_header_rows(table_id, 2);
});
```

The table must exist and no merged owner may cross the prefix boundary. Invalid
counts/spans throw before publication; equal values author no revision. The
immutable document retains one source, IDs, anchors and ordinary undo/redo.
Insertion strictly inside the prefix extends it; insertion at its end is data.
Deleting a header reduces the prefix; grid refinement scales it. Table splitting
partitions prefix membership. Join combines prefixes only while all upper rows
are headers; otherwise a lower nonzero prefix makes join incompatible.

## Layout and interaction

Only the outer in-flow table paginates. Measured vertically connected row bands
remain intact except for the opt-in simple profile in SDK 0.18
([row continuations](TABLE-ROW-CONTINUATIONS.md)). The original prefix stays with
the first feasible data fragment. Later pages
receive copied measured header geometry before the next data band. A prefix plus
any following band must fit the body; impossible cases reject explicitly instead
of looping or clipping away authored rows. All-header tables stay together.
Nested contents in a repeated outer header repeat with their owning row, retaining
independent grids/text direction. Independently paginating nested tables and
vertically connected row bands remain unsupported. Simple direct-paragraph rows
can now split at independent whole-line cell boundaries; header lookahead reserves
the same feasible first piece, rather than the entire oversized source row.

Derived `LineBox`, `LayoutCell` and `LayoutRow` occurrences set `repeated=true`,
retain source IDs, and use the ordinary page-coordinate clips, rotations and
renderer. Input returns the clicked page and canonical text position. Selection
paints every occurrence. Header-bottom paint wins at a continuation/data junction,
with no coincident data-top border. Row-height measurements ignore copies.
The writer remembers the nearest clicked caret page across relayout/history;
editing a continuation changes its sole source and updates all views. Row/corner
resize handles remain on original rows; repeated copies do not create ambiguous
height handles. Column/source properties still operate on the canonical table.

## Host, storage and qualification

Typelior's Row properties and Header rows command edit a private draft, preflight
layout, then publish one revision-checked transaction. Cancel publishes nothing.
Conditional recovery v18 extends complete v17 with unique complete table-ID/count
records; zero defaults preserve historical exact bytes. Existing SQLite schema
and engine ownership remain unchanged.

Host-owned tests cover topology/history, three-page two-row layout, hits/selection,
source uniqueness, orphan/impossible-fit guards, independent searchable PDF and
identical raster header strips, native shared-view edits/history, and recovery.
This native profile does not claim general Word/DOCX parity or physical DPI/input
qualification. Splitting rows, floating tables and full professional flow remain
open. Prefix semantics are consistent with the leading-row rule described in
[Microsoft's TableHeader reference](https://learn.microsoft.com/en-us/dotnet/api/documentformat.openxml.wordprocessing.tableheader?view=openxml-3.0.1).

A preceding keep-with-next paragraph reserves the complete prefix and first data
band as the next table fragment. The same calculation drives table placement;
reserving only the first header band could leave the introduction on an earlier
page. A dedicated regression places this chain near the previous page's bottom.

## Keep a fitting table together (SDK 0.17)

`TableProperties::keep_together` defaults to false. The existing validated
`Edit::set_table_properties` authors the option in one history step; equal values
are no-ops. Splits inherit it, join requires matching properties. Canonical layout
measures all intact bands. If their total fits one page body but not the remaining
space, move the whole table to the next page. If it is taller than the body,
ordinary band pagination and repeated headers remain active. Keep-with-next
paragraph lookahead reserves the whole table only when that complete group is
feasible; oversized groups fall back to the existing minimum-fragment policy.

Nested tables remain inside their parent intact band. This does not implement
splitting an oversized row or floating placement. Typelior's Table page owns the
private checkbox/preflight, writer owns no new state. Conditional v19 appends the
complete unique table-ID/boolean set to complete v18; false defaults retain exact
older encodings and the SQLite schema is unchanged. Rebuild static SDK clients.
Host tests exercise fitting/oversized tables, repeated headers, chained
introductions, history/split/join, private drafts and isolated recovery.

## Nested continuation, SDK 0.18.2

Measured CellUnit index ranges let the private table_pagination planner move intact
child row bands between outer-row pieces. Nested repeat headers, keep-together,
source identities and parent caret ownership share canonical geometry. Main
emission preserves nested repeated flags. Public ABI/model and checkpoint v20 are
unchanged; static consumers must rebuild for the behavior patch. See engine
TABLE-ROW-CONTINUATIONS.md and writer ADR 084 for the precise profile and limits.
