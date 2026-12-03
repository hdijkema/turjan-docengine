# Preferred table columns, SDK 0.9

Table::column_widths is an optional-by-empty vector of physical twip widths. Empty
retains automatic equal columns filling the containing page/cell. A nonempty
vector has exactly columns entries, each greater than the current 216-twip combined
cell padding, with a total fitting Twips. Edit::set_table_column_widths validates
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
