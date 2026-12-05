# Shared table appearance, SDK 0.14

## Ownership and editing contract

The existing logical grid is the single border authority. `Table::borders` stores
sparse `(horizontal,row,column,CellBorder)` overrides of logical grid segments.
Horizontal rows range 0..rows, columns 0..columns-1; vertical rows range 0..rows-1,
columns 0..columns. Duplicate/outside segments reject. Colors are RGB 0xRRGGBB or
`automatic_color`. Line kinds are none, solid, dotted, dashed and double; visible
widths are 1..1440 twips. None is an explicit removal; missing means inherit.

`Edit::format_table_borders` closes the rectangle over merged ownership and applies
all/outside/inside/one-side/horizontal/vertical scope. A null border restores
inheritance. Calls validate before publication; identical intent is a no-op.
Shared segments avoid opposing-cell conflicts. A merge hides internal segments
without deleting them; refinement subdivides old physical edge pieces, while new
interior edges inherit. Band edits remap segments. Table split duplicates its cut
boundary; join retains the upper boundary when both sides authored it.

Cell-owned `CellShading` supplies background, foreground and clear/hatch/cross/
25/50/75-percent pattern. Automatic background inherits the table preset, not the
application theme; automatic pattern foreground is black. Explicit white is the
way to suppress an inherited fill. New/split cells inherit owner appearance and
merge retains the surviving owner. No paragraph formatting is changed.

Grid/plain/blue/gray/green presets have header/total/first/last-column and alternating
row/column flags. Header here is an appearance option, not repeating-page header
semantics. Per-cell fill and per-segment border overrides win over presets.

## Layout, output and host

Completed layout resolves cell shading and emits `LayoutPage::borders` once per
visible shared segment. Merged internal segments stay hidden. Nested cells retain
ancestor clipping. Cairo paints fills/patterns before text and vector borders after
text; both direct raster and embedded-font PDF consume the same geometry. Selection
palettes suppress cell fills/patterns for readable selected text.

The Typelior Borders and shading dialog composes existing FLTK controls, the shared
color chooser and optional numbers. It retains a private draft and displays a
canonical synthetic 3x3 preview. OK validates a real document copy and publishes
one expected-revision edit; Cancel leaves the document untouched. Untouched mixed
shading values stay independent. The reusable writer invalidates border-only
changes even when no glyph geometry changed. Recovery v16 preserves appearance.

Tests exercise invalid input/rollback, no-op, merge/refine/bands/split/join, isolated
reopening, actual modal callbacks/Cancel/Undo/readonly, shared edge counts and
independent PDF raster color/pattern samples. General DOCX conflict resolution,
rotated cell text, split-row flow and physical-input qualification are not implied.
