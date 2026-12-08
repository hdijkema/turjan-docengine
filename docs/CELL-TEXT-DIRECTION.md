# Cell text direction, SDK 0.15

`Story::text_direction` is horizontal, clockwise (90 degrees) or counterclockwise
(270 degrees), only on cell owners. `Edit::set_cell_text_direction` validates owner
and enum, does not alter UTF-8/paragraph IDs, and is a no-op for equal values.
New/refined cells inherit direction; merge retains its surviving owner's direction.
This rotates direct paragraph flows. Nested table blocks keep their own grid and
cell directions; parent rotation does not rotate a child table's topology.

## Layout and input

Horizontal shaping remains the glyph/cluster authority. `LineRotation` retains a
quarter-turn reference frame in canonical twips; `line_point` and inverse projection,
`line_rectangle`, `line_bounds` and `caret_rectangle` map that retained geometry to
physical page coordinates. Nested/page translations move the reference frame too.
Carets become horizontal strokes for vertical text. Exact row/ancestor clips apply
in physical space, with horizontal cell clipping for perpendicular overflow.

For auto/minimum rows, a direct rotated paragraph uses intrinsic advance capped
by the physical cell content width and page text height, respecting an authored
minimum. Long text wraps into columns rather than inflating an intact ancestor. An all-exact row span divides
its usable inline height across direct paragraphs and wraps within that budget.
Across-axis overflow is retained and reported, with first columns visible in
reading order. Paragraph spacing and successive blocks retain physical vertical
flow. These are explicit native semantics, not an assertion of Word layout parity.

Hit testing inversely projects physical coordinates to retained caret stops.
Selection rectangles and renderer ink bounds use the same quarter-turn. Cairo
applies the canonical transform after physical cell/ancestor clips, before glyphs,
highlight and decorations; PDF retains searchable text and exact font resources.
The writer uses projected caret/reveal/context/IME geometry and orientation-aware
arrow navigation. Paint matching includes rotation/clip inputs; no full document
refresh is required just to rotate text.

## Host and persistence

Cell properties offers Keep existing / Horizontal / Rotate 90 / Rotate 270.
Untouched mixed directions stay independent. Candidate layout is private, Cancel
publishes nothing, and OK uses one revision-checked edit. Conditional payload v17
extends complete v16 with complete unique cell-ID/direction records. Defaults keep
older exact byte profiles; old readers reject v17. SQLite schema is unchanged.

Qualification targets model/no-op/inheritance/invalid rollback, isolated reopen,
line projection/hit/caret/selection, native arrows/draft/history, partial/full pixel
comparison, nested direction isolation and independent PDF/raster checks. Device
DPI/physical input, East Asian upright vertical shaping, full OOXML textDirection
variants and new Word reference comparisons remain separate gates.


## One user action through the layers

```mermaid
flowchart LR
    A[Host Cell properties draft] --> B[Private canonical preflight]
    B --> C[Revision-checked Edit]
    C --> D[Immutable Story direction]
    D --> E[Shaping plus quarter-turn frame]
    E --> F[Cairo raster and searchable PDF]
    E --> G[Projected writer caret and selection]
    G --> H[Inverse hit to UTF-8 position]
```

Paragraph alignment positions ink inside the inline budget; it must not inflate
intrinsic advance during the unwrapped measuring pass. Content fitting measures
rotated text along its physical across axis. Hit testing uses the full paragraph
inline band, including centered blank space, then resolves the nearest logical
caret. Native and headless tests cover these centered multiline cases explicitly.

## SDK 0.22.1: final peer-height frames

Direct top-aligned rotated paragraphs now share one frame, with paragraph spacing
advancing across columns. A larger final peer/span row height replaces their
provisional intrinsic inline budget. Clockwise frames start at the full usable
right edge; counterclockwise frames start at the left. AutoFit measures the same
resolved columns. Searchable PDF, hit/caret/selection and screen paint all consume
this retained geometry, with no widget-specific workaround or XML-side layout.

The seven source-hashed Word controls check text column breaks, not exact font,
row-border or full page geometry. Existing bounded intrinsic auto-height remains
for rows not enlarged by peers; Word can instead keep a very short all-rotated
row and overflow its cross axis. Center/bottom physical alignment and a rotated
story that itself owns a nested table retain the earlier native profile. These
limits must not be described as general Word-compatible rotated-cell layout.

## SDK 0.22.2: short automatic rows

A compact one-line-height inline span is tried for direct top-aligned, single-row
automatic cells. It is accepted only with no shaping/cross-axis overflow, so short
text can occupy several visible columns in a low row. Longer/narrower content
keeps its bounded intrinsic span. Authored minimum/exact rows, vertical spans and
stories containing nested tables retain their earlier policy. Larger peers still
replace a compact provisional frame. AutoFit and renderer/viewport geometry use
that same result. An owned source-hashed Word input confirms five short columns;
its remaining outer-border/metric differences and Word's clipped long auto rows
stay open. No document text is removed to obtain a short row.
