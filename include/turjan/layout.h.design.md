# Initial canonical paragraph/page layout API

The optional turjan::layout target consumes a retained immutable Snapshot and
explicit FontBinding fallback lists. Bindings match the authored family/bold/italic
request; bytes are provided by the host, never discovered through FLTK or an OS
font picker. Size stays in authored twips. LayoutOptions supplies explicit language,
base direction and the default tab interval; these are part of result identity.

LayoutResult owns the source snapshot and page/line/run/cluster/caret geometry.
Each ShapedRun retains the exact immutable font bytes/face. Glyph advances may
include basic word-space justification applied by layout. Coordinates are physical
twips, x-right/y-down, except the underlying y-up font offsets: a painter subtracts
offset_y from the line baseline. The result has no viewport/DPI or GUI resource.

CaretStop offsets are logical paragraph UTF-8 boundaries. A logical position may
have different stops at a bidi or wrapped boundary; Hit records the particular
page/line/stop. Internal ligature subdivision is marked approximate when usable
GDEF font carets are unavailable. ClusterBox maps individual grapheme cells for
selection painting; adjacent visual cells can be merged without assuming logical
and visual order coincide. Collapsed trailing spaces retain offsets but zero width.

layout_document rejects unsupported rich topology/inline fields, missing style
bindings or uncovered text rather than silently flattening/substituting it. Oversize
graphemes/lines terminate with explicit horizontal/vertical overflow issues. It
never edits source/history. A view must compare source identity/revision before
publishing a worker result. hit_test and selection_boxes use only stored geometry.

See docs/LAYOUT.md for the exact first profile and remaining typography limits.
Typelior owns installed API scenarios, bidi conformance, canonical image/PDF output
and an independent PDF verifier. This is basic full layout, not incremental layout,
an interactive paginated FLTK view or arbitrary Word compatibility.

## Cooperative cancellation

layout_document now accepts an optional std::stop_token after options. Cancellation
throws LayoutCancelled without mutating input. This is a source-compatible call
extension but changes the experimental C++ symbol: rebuild installed consumers.
LayoutSession uses this boundary to coalesce work across shared views. Stop checks
surround decoder/grapheme/itemization, line fitting and paragraph operations;
third-party calls are not forcefully interrupted.

## Basic rectangular table geometry

LineBox::story identifies body/cell ownership. LayoutPage::cells contains LayoutCell
values: table/story IDs, row/column, physical rectangle, padding and border in twips.
This is derived geometry, owned with LayoutResult, never persisted authored state.
Consumers of experimental 0.1 must rebuild after these public structure changes.

Basic tables occupy the body content width, divide it into equal columns, use
108-twip padding and a 10-twip grid, and measure row height from all cell paragraphs.
Rows paginate intact. Oversized rows, nested tables, cell page-break-before,
anchored objects and inline fields reject explicitly. hit_test first resolves the
containing cell; selection_boxes accepts one story and excludes unrelated columns.
Tests cover the installed API and independent multi-page raster/PDF output.
