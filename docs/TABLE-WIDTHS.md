# Preferred table columns, SDK 0.9

Table::column_widths is an optional-by-empty vector of physical twip widths. Empty
retains automatic equal columns filling the containing page/cell. A nonempty
vector has exactly columns entries, each positive, with physical cell extents validated against their current
left/right margins, with a total fitting Twips. Edit::set_table_column_widths validates
before assignment; equal values publish no revision. Values live in immutable
snapshots and ordinary atomic Undo/Redo, never in widget pixels or font caches.

Column insertion copies an adjacent preferred width; removal removes that column's
width. Row edits leave the width vector alone. Existing cells/text retain IDs.
Adding this public Table member requires rebuilt static consumers: SDK 0.9.0,
fltk-writer 0.1.2. No FLTK/SQLite dependency enters the engine.

## Layout

A preferred total narrower than its parent stays physically narrow and left
aligned. A wider total fits down to the containing width in preferred proportions.
Structural minima account for nested tables: each column must accommodate cell
padding plus its child grid. The public table_column_minimums query returns these
font-independent constraints for interactive clients. Constrained preferred
columns are fixed at their minima, then the remaining width is redistributed.
An impossible containing width rejects explicitly; glyph overflow is a separate
reported text-layout condition. Outer rows still paginate intact.

The resulting LayoutCell boxes drive paragraph wrapping, nested layout, hit tests,
caret/selection, raster borders and PDF. No independent screen table geometry is
introduced. Preferred sizing does not implement floating tables, merges, cell
shading, repeated headers or split rows; the host table plan tracks them.

## Widget interaction and persistence

fltk-writer hits internal separators in current geometry, chooses nested edges
first, and uses logical-pixel hit tolerance with twip deltas. First drag materializes
the resolved column widths, changes only the neighboring pair and preserves the
current total extent. A dashed guide moves without publishing/reflowing the shared
document. Release commits once against the original revision; Escape, loss of focus,
read-only/viewport changes or a newer document cancel. Undo restores automatic mode
when the original vector was empty. Guide-only feedback is not live document reflow.

Typelior conditionally adds payload v10, extending complete v9 with owner-checked
width records; absent widths keep exact historical v1-v9 byte profiles. SQLite
schema stays unchanged. Readers reject unsupported future versions and malformed,
truncated, duplicate or unknown width records. Older apps reject v10 explicitly.

## Qualification

Core host tests cover validation/no-op, immutable snapshots, history, imported
checkpoints and band edits. Native canvas tests cover multiple zooms, release-only
publication, exact history, selection retention, Escape, concurrent edits and
read-only rejection. Layout/PDF fixtures compare unequal outer/nested columns,
structural minima, hits and independent rasterized PDF borders. Installed consumers
must resolve the SDK independently. Full Word/DOCX parity, general geometry edits,
large-table performance, physical-input and accessibility qualification remain open.

Automatic equal-width tables retain their historical geometry. If equal columns
cannot contain nested structural minima, layout rejects explicitly; only authored
preferred widths use constrained redistribution. Hover in the native widget scans
only the current page; recursive preparation happens on mouse-down.


## SDK 0.14 sizing and margins

`TableProperties::relative_width` is 0 for physical width or 1..10000 for
hundredths of a percent of the full containing text extent before indentation. Preferred
columns are weights in percent mode. Changing the parent extent recomputes width;
`table_column_widths` accepts the already resolved physical extent and does not
apply the percentage twice. `right_to_left` mirrors logical column positions;
physical left/right margins retain their meaning. This is separate from paragraph
bidi direction or rotated cell text.

Each cell story owns `CellMargins {top,right,bottom,left}` in twips, default 108
per side. Each side is bounded to 144000 twips; non-cell stories retain defaults.
Nested structural minima include actual horizontal margins. New/split cells copy
the neighboring/source margins; a merged owner retains its upper-left margins.
Impossible private candidate layouts reject without publishing a revision.

`LayoutPage::rows` describes every logical row independently of visible spans.
`table_row_heights` reads those resolved heights. `table_content_widths` measures
unwrapped paragraphs with the exact supplied font bindings and nested tables,
then fits structural minima to the parent. It does not read OS fonts or edit state.

Writer 0.1.8 offers row-edge and bottom-right-corner guides, equal row distribution,
content/window fitting and immutable `LayoutSession::preview`. Release preflights
the candidate, then commits one revision-checked edit. Corner sizing makes width
physical and preserves proportions; row sizing preserves an existing exact rule
or authors a minimum. Equal rows use the tallest selected resolved row, avoiding
accidental clipping. Window fit uses 100% parent width. The host offers numeric
percent/cm width, RTL grid order and independent cell margin controls.

Conditional recovery v15 stores complete ID-keyed geometry records; old default
profiles remain byte-compatible. Tests cover guide/release/Cancel/Undo at several
zooms, canonical relative geometry, nested clipping and isolated SQLite reopening.
True device DPI/physical input and long-document qualification are separate gates.

## Modern percentage measurement (SDK 0.20.3)

Relative table width uses the full containing text extent, before table indent;
indent affects placement. Cell margins are internal and never enlarge this basis.
For nested tables the parent is the containing cell content box. Layout and DOCX
export share private table_width_budget; physical/automatic fitting is unchanged.
DOCX output explicitly selects compatibility mode 15. Legacy/default-mode percent
tables require an unsupported-import decision rather than silently claiming the
same measurement. Eleven retained Word/native probes cover the modern basis;
outer-border grid/origin differences remain open (see host QUALITY).
