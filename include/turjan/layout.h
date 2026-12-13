// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/shaping.h"
#include <stop_token>

namespace turjan {
namespace detail {struct LayoutFlow;}

struct FontBinding {
    std::string family;
    bool bold = false;
    bool italic = false;
    std::vector<FontFace> faces; // Ordered explicit fallback, whole graphemes only.
};
enum class BaseDirection { automatic, left_to_right, right_to_left };
struct LayoutOptions {
    std::string language = "nl";
    BaseDirection direction = BaseDirection::automatic;
    Twips default_tab = 720;
};
struct CaretStop {
    std::size_t byte_offset; // Logical paragraph UTF-8 boundary, not a glyph index.
    double x;
    bool approximate = false; // Internal ligature division without a font caret.
};
struct PlacedRun {
    std::size_t first; // Paragraph byte offset of shaped.text[0].
    ShapedRun shaped;
    double x;
    CharacterStyle style; // Effective authored paint, kept apart from font resources.
    double baseline_shift = 0; // Twips, negative above the ordinary line baseline.
    double inline_scale = 1; // Derived cell fit, independent of authored character scale.
    bool generated=false; // Derived list/note text; source caret/cluster geometry belongs to LineBox.
};
struct ClusterBox {
    std::size_t first;
    std::size_t last;
    double left;
    double right;
};
struct VerticalClip {
    double top,bottom;
    bool operator==(const VerticalClip&) const = default;
};
struct LineRotation {
    CellTextDirection direction=CellTextDirection::horizontal;
    double x=0,y=0,width=0,height=0; // Virtual paragraph block, canonical page twips.
    bool operator==(const LineRotation&) const = default;
};
struct LayoutPoint { double x,y; };
struct LayoutRectangle { double x,y,width,height; };
struct HorizontalClip { double left,right; bool operator==(const HorizontalClip&) const = default; };
struct InlineImage {
    ObjectId object;
    double x,width,height; // x in page twips; top is line.baseline-height.
    std::shared_ptr<const ImageData> pixels; // Immutable ownership retained across views.
    std::int32_t rotation=0; // Clockwise center rotation in DrawingML units.
    bool operator==(const InlineImage&) const = default;
};
struct InlineRule {
    double x,y,width,thickness; // x page twips, y relative to line baseline.
    std::uint32_t color=0x1000000;
    bool operator==(const InlineRule&) const = default;
};
struct LineBox {
    ParagraphId paragraph;
    std::size_t first;
    std::size_t last; // Excludes a consumed LF; includes collapsed trailing spaces.
    double left;
    double top;
    double baseline;
    double width;
    double height;
    SharedVector<PlacedRun> runs;
    SharedVector<CaretStop> carets;
    SharedVector<ClusterBox> clusters;
    LineRotation rotation;
    std::optional<HorizontalClip> horizontal_clip; // Rotated cell text may overflow across its inline axis.
    StoryId story = body_story; // Body or one table-cell story; selection scope.
    bool clip_to_line = false; // Exact line spacing clips ink to this vertical box.
    std::optional<VerticalClip> vertical_clip; // Final cell/ancestor bounds; canonical content remains intact.
    bool repeated=false; // Derived continuation header occurrence; same logical source.
    std::vector<InlineImage> images;
    std::vector<InlineRule> rules; // Mathematical rules use retained glyph coordinates.
    bool page_break_after=false; // Consumed source FF, independent of paragraph boundaries.
    std::uint8_t text_column=0; // Physical body flow area; never a source story or table column.
    std::optional<HorizontalClip> background_band; // Absolute inline extent; follows line height/rotation/clips.
    std::uint32_t background=automatic_color;
};
struct LayoutCell {
    ObjectId table;
    StoryId story;
    std::size_t row, column;
    double left, top, width, height;
    double padding = 108, border = 10; // Legacy defaults; Story.margins and page.borders are authoritative.
    std::size_t rows=1,columns=1; // Logical extent of this unique cell owner.
    std::optional<VerticalClip> vertical_clip; // Nested geometry clipped by containing cells.
    CellShading shading; // Resolved table style plus cell override; paint only.
    bool repeated=false;
    bool continues_before=false,continues_after=false; // Derived pieces, one canonical owner.
    bool operator==(const LayoutCell&) const = default;
};
// Quarter-turn projection between retained horizontal shaping and physical page.
// Valid immutable line and finite coordinates required. Pure, no ownership changes.
// caret_rectangle throws for an outside stop; other helpers do not validate input.
// Rectangles enclose transformed corners; caret rectangles have zero stroke width
// (or zero height after rotation). Host adds device stroke thickness, never reflows.
LayoutPoint line_point(const LineBox& line,double x,double y);
LayoutPoint inverse_line_point(const LineBox& line,double x,double y);
LayoutRectangle line_rectangle(const LineBox& line,double x,double y,double width,double height);
LayoutRectangle line_bounds(const LineBox& line);
LayoutRectangle caret_rectangle(const LineBox& line,std::size_t stop);
// Visible vertical geometry; zero height means fully clipped, not deleted content.
// Line intersection also clips hit/selection/caret to its containing cell chain.
VerticalClip visible_vertical_bounds(const LineBox& line);
VerticalClip visible_vertical_bounds(const LayoutCell& cell);
struct LayoutRow {
    ObjectId table;
    std::size_t row;
    double left,top,width,height;
    std::optional<VerticalClip> vertical_clip;
    bool repeated=false;
    bool continues_before=false,continues_after=false;
    double source_height=0; // Original measured height for flowed geometry; zero uses height.
};
struct LayoutBorder {
    double x1,y1,x2,y2;
    CellBorder style;
    std::optional<VerticalClip> vertical_clip;
    bool operator==(const LayoutBorder&) const = default;
};
struct LayoutFrame {
    ObjectId object;
    double left,top,width,height;
    std::uint32_t background;
    CellBorder border;
    bool operator==(const LayoutFrame&) const = default;
};
struct LayoutPage {
    SharedVector<LineBox> lines;
    SharedVector<LayoutCell> cells;
    SharedVector<LayoutRow> rows;
    SharedVector<LayoutBorder> borders;
    SharedVector<LayoutFrame> frames; // Authored floating rectangles, separate from table cells.
    std::uint64_t display_number=0; // Final section-aware page label; never stored document text.
};
enum class LayoutIssueKind { horizontal_overflow, vertical_overflow };
struct LayoutIssue { LayoutIssueKind kind; Position at; };
struct LayoutResult {
    Snapshot document; // Exact revision/input ownership; compare before applying to a view.
    LayoutOptions options;
    std::string profile; // Explicit library/data profile, not a Word-compatibility claim.
    std::vector<LayoutPage> pages;
    std::vector<LayoutIssue> issues;
    std::shared_ptr<const detail::LayoutFlow> flow; // Private derived restart state; never persisted.
    std::size_t measured_paragraphs=0,reused_paragraphs=0,measurement_cache_bytes=0; // Derived worker diagnostics, never authored/persisted.
};
struct Hit {
    Position at;
    std::size_t page; // Zero-based indexes into this immutable LayoutResult.
    std::size_t line;
    std::size_t stop;
};
struct SelectionBox { std::size_t page; double x; double y; double width; double height; };

class LayoutCancelled : public std::runtime_error {
public:
    LayoutCancelled() : std::runtime_error("Layout cancelled") {}
};

// goal: Lay out body/cell paragraphs and basic rectangular tables with exact fonts.
// pre: Valid snapshot, unique style bindings with nonempty fallback lists.
// result: Owned canonical line/page/glyph geometry; no document mutation or GUI.
//         Tables use physical/relative preferred columns and auto/minimum/exact
//         rows, cell-owned margins and shared styled borders/shading. Exact
//         overflow remains authored and clips. Defaults retain 108-twip margins.
//         Direct top-aligned rotated paragraphs share one frame and use resolved
//         peer/span height when larger than their provisional intrinsic budget.
//         Nested cells measure recursively, up to 16 table levels; outer rows
//         paginate intact unless opt-in simple row continuation is supported:
//         horizontal cells with per-piece vertical alignment and direct text.
//         Oversized flexible nested bands use the same planner recursively,
//         reserving enclosing margins and all header prefixes. Nested/outer
//         headers repeat with their following data (also inside nested tables).
//         Connected outer spans can split flexible logical rows when every
//         connected row permits it. Cell
//         keep-with-next chains reserve feasible successor starts, relaxing
//         impossible links on a fresh body before widow/keep-lines preferences.
//         Exact/header outer rows and rotated outer cells stay intact; oversized
//         unsupported bands reject. Whole lines keep canonical UTF-8 identities.
//         Excessive nesting and cell page breaks reject.
//         Managed LTR endnotes use atomic source references and appended paragraph
//         stories with default separators; primary/continuation pages share flow.
//         Managed footnotes reserve a page footer before body placement and retain
//         source paragraph continuations. Footnote-bearing table bands stay intact.
//         Feasible short notes start with references; impossible co-located starts
//         may defer later notes in source order. Explicit footnote page breaks reject.
//         Page-restart/bidi/hidden/legacy notes, note tables, other objects,
//         inline fields and uncovered text reject explicitly.
//         An optional stop token throws LayoutCancelled at cooperative boundaries.
// internals: FriBidi paragraph levels + per-line reorder, HB script/font runs,
//            libunibreak opportunities, greedy physical line/page flow. Retains fonts
//            in shaped runs; no screen DPI, OS font discovery or independent reflow.
LayoutResult layout_document(Snapshot document, const std::vector<FontBinding>& fonts,
                             const LayoutOptions& options = {}, std::stop_token stop = {});

// goal: Resolve structural minimum column widths, including nested cell tables.
// pre: Valid immutable state; existing table ID, nesting at most 16 levels.
// result: Twip minima (actual horizontal margins plus text space); no mutation/fonts.
// internals: Recurse over owned cell stories; maximum requirement in each column.
std::vector<double> table_column_minimums(const DocumentState& state, ObjectId table);
// Resolve physical unit widths within an already available extent (indent excluded).
std::vector<double> table_column_widths(const DocumentState& state,ObjectId table,double available);
// Complete physical logical-row heights, including rows hidden by spanning owners.
// Requires current validated layout containing this table; no remeasurement or mutation.
std::vector<double> table_row_heights(const LayoutResult& layout,ObjectId table);
// Intrinsic unwrapped paragraph/nested widths fitted to a parent extent using
// canonical shaping and structural minima. Does not mutate state or substitute fonts.
std::vector<Twips> table_content_widths(const DocumentState& state,ObjectId table,double available,
    const std::vector<FontBinding>& fonts,const LayoutOptions& options={});

// goal: Map physical page coordinates or a logical selection onto canonical layout.
// pre: Valid result, zero-based page; selection stays in one body/cell/note story and
//      cannot cross an intervening table. Endpoints are grapheme boundaries.
// result: Closest valid caret or physical selection rectangles; reversed ranges work.
//         Ambiguous bidi/wrap positions retain distinct stops; Hit identifies one.
// internals: Use stored line/caret/grapheme geometry, never reshape or query FLTK.
Hit hit_test(const LayoutResult& layout, std::size_t page, double x, double y);
std::vector<SelectionBox> selection_boxes(const LayoutResult& layout, TextRange range);
// Mixed source blocks: whole visible cells (including nested content) and
// clipped paragraph intervals. Derived geometry only; no document mutation.
std::vector<SelectionBox> selection_boxes(const LayoutResult& layout, const BlockSelection& range);

} // namespace turjan
