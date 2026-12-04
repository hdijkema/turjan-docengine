// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/shaping.h"
#include <stop_token>

namespace turjan {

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
struct LineBox {
    ParagraphId paragraph;
    std::size_t first;
    std::size_t last; // Excludes a consumed LF; includes collapsed trailing spaces.
    double left;
    double top;
    double baseline;
    double width;
    double height;
    std::vector<PlacedRun> runs;
    std::vector<CaretStop> carets;
    std::vector<ClusterBox> clusters;
    StoryId story = body_story; // Body or one table-cell story; selection scope.
    bool clip_to_line = false; // Exact line spacing clips ink to this vertical box.
    std::optional<VerticalClip> vertical_clip; // Final cell/ancestor bounds; canonical content remains intact.
};
struct LayoutCell {
    ObjectId table;
    StoryId story;
    std::size_t row, column;
    double left, top, width, height;
    double padding = 108, border = 10; // Canonical twips, current equal-column profile.
    std::size_t rows=1,columns=1; // Logical extent of this unique cell owner.
    std::optional<VerticalClip> vertical_clip; // Nested geometry clipped by containing cells.
    bool operator==(const LayoutCell&) const = default;
};
// Visible vertical geometry; zero height means fully clipped, not deleted content.
// Line intersection also clips hit/selection/caret to its containing cell chain.
VerticalClip visible_vertical_bounds(const LineBox& line);
VerticalClip visible_vertical_bounds(const LayoutCell& cell);
struct LayoutPage {
    std::vector<LineBox> lines;
    std::vector<LayoutCell> cells;
};
enum class LayoutIssueKind { horizontal_overflow, vertical_overflow };
struct LayoutIssue { LayoutIssueKind kind; Position at; };
struct LayoutResult {
    Snapshot document; // Exact revision/input ownership; compare before applying to a view.
    LayoutOptions options;
    std::string profile; // Explicit library/data profile, not a Word-compatibility claim.
    std::vector<LayoutPage> pages;
    std::vector<LayoutIssue> issues;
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
//         Tables use auto/preferred columns, auto/minimum/exact logical row heights,
//         108-twip padding/10-twip grid; exact overflow remains authored and clips.
//         Nested cells measure recursively, up to 16 table levels; outer rows
//         paginate intact. Oversized rows, excessive nesting, cell page breaks,
//         objects/inline fields and uncovered text reject explicitly.
//         An optional stop token throws LayoutCancelled at cooperative boundaries.
// internals: FriBidi paragraph levels + per-line reorder, HB script/font runs,
//            libunibreak opportunities, greedy physical line/page flow. Retains fonts
//            in shaped runs; no screen DPI, OS font discovery or independent reflow.
LayoutResult layout_document(Snapshot document, const std::vector<FontBinding>& fonts,
                             const LayoutOptions& options = {}, std::stop_token stop = {});

// goal: Resolve structural minimum column widths, including nested cell tables.
// pre: Valid immutable state; existing table ID, nesting at most 16 levels.
// result: Twip minima (216 padding plus text space); no document mutation/fonts.
// internals: Recurse over owned cell stories; maximum requirement in each column.
std::vector<double> table_column_minimums(const DocumentState& state, ObjectId table);
// Resolve physical unit widths within an already available extent (indent excluded).
std::vector<double> table_column_widths(const DocumentState& state,ObjectId table,double available);

// goal: Map physical page coordinates or a logical selection onto canonical layout.
// pre: Valid result, zero-based page; selection stays in one body/cell story and
//      cannot cross an intervening table. Endpoints are grapheme boundaries.
// result: Closest valid caret or physical selection rectangles; reversed ranges work.
//         Ambiguous bidi/wrap positions retain distinct stops; Hit identifies one.
// internals: Use stored line/caret/grapheme geometry, never reshape or query FLTK.
Hit hit_test(const LayoutResult& layout, std::size_t page, double x, double y);
std::vector<SelectionBox> selection_boxes(const LayoutResult& layout, TextRange range);

} // namespace turjan
