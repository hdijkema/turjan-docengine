// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
#include "table_measurement.h"
#include <algorithm>
#include <charconv>
#include <numeric>
#include <tuple>

namespace turjan::docx {
namespace {
constexpr const char *patterns[]{"clear",      "horzStripe", "vertStripe", "reverseDiagStripe",
                                 "diagStripe", "horzCross",  "diagCross",  "pct25",
                                 "pct50",      "pct75"};
// Overlay declared Word sides on inherited physical padding.
CellMargins read_margins(Node node, CellMargins base, Context &context) {
    Twips *sides[]{&base.top, &base.right, &base.bottom, &base.left};
    const char *names[]{"top", "right", "bottom", "left"};
    for (std::size_t i = 0; i < 4; ++i) {
        auto n = child(node, names[i]);
        if (!n && i == 1)
            n = child(node, "end");
        if (!n && i == 3)
            n = child(node, "start");
        if (!n)
            continue;
        if (attr(n, "type", "dxa") != "dxa")
            context.issue("cell-margin-unit", context.part, attr(n, "type"));
        const auto v = integer(n, "w");
        if (v < 0)
            context.issue("negative-cell-margin", context.part, std::to_string(v));
        *sides[i] = std::max(0, v);
    }
    return base;
}
void write_margins(Node node, const CellMargins &margins) {
    const Twips sides[]{margins.top, margins.right, margins.bottom, margins.left};
    const char *names[]{"top", "right", "bottom", "left"};
    for (std::size_t i = 0; i < 4; ++i) {
        auto n = add(node, names[i]);
        set(n, "w", sides[i]);
        set(n, "type", "dxa");
    }
}
// Convert supported line styles and eighth-point widths to canonical shared edges.
CellBorder read_border(Node node, Context &context) {
    CellBorder result;
    const auto kind = attr(node, "val", "single");
    if (kind == "nil" || kind == "none")
        result.line = BorderLine::none;
    else if (kind == "single")
        result.line = BorderLine::solid;
    else if (kind == "dotted")
        result.line = BorderLine::dotted;
    else if (kind == "dashed" || kind == "dashSmallGap")
        result.line = BorderLine::dashed;
    else if (kind == "double")
        result.line = BorderLine::double_line;
    else
        context.issue("table-border-style", context.part, kind);
    const auto width = integer(node, "sz", 4);
    if (width < 0 || width > 13104)
        throw std::invalid_argument("DOCX border size outside profile");
    result.width = std::max(1, (width * 5 + 1) / 2);
    result.color = read_theme_color(node, "color", "themeColor", "theme-border-color", context);
    validate_cell_border(result);
    return result;
}
// Write the canonical line style and width; widths between eighth-point steps are
// rounded and reported as information.
void write_border(Node parent, const char *name, const CellBorder &border, Context &context) {
    auto node = add(parent, name);
    constexpr const char *kinds[]{"none", "single", "dotted", "dashed", "double"};
    set(node, "val", kinds[static_cast<std::size_t>(border.line)]);
    if (border.line != BorderLine::none) {
        if (border.width * 2 % 5)
            context.issue("border-precision", context.part, "Border width requires eighth-point rounding",
                          DocxIssueKind::information);
        set(node, "sz", std::max(1, border.width * 2 / 5));
        set(node, "color", write_color(border.color));
    }
}
// Map declared fill/pattern colors without resolving theme-dependent effects.
CellShading read_shading(Node node, Context &context) {
    CellShading result{read_theme_color(node, "fill", "themeFill", "theme-shading", context),
                       read_theme_color(node, "color", "themeColor", "theme-shading", context),
                       ShadingPattern::clear};
    const auto v = attr(node, "val", "clear");
    const auto found = std::find(std::begin(patterns), std::end(patterns), v);
    if (found == std::end(patterns)) {
        if (v != "nil")
            context.issue("cell-shading-pattern", context.part, v);
    } else
        result.pattern = static_cast<ShadingPattern>(found - std::begin(patterns));
    return result;
}
void write_shading(Node parent, const CellShading &shading) {
    if (shading == CellShading{})
        return;
    auto node = add(parent, "shd");
    set(node, "val", patterns[static_cast<std::size_t>(shading.pattern)]);
    set(node, "fill", write_color(shading.background));
    set(node, "color", write_color(shading.foreground));
}
// Store a shared segment once. Direct cell borders override table defaults;
// competing cell definitions report the conflict rather than claiming Word's
// complete border-precedence algorithm has been implemented.
void edge(Table &table, bool horizontal, std::size_t row, std::size_t column, CellBorder border) {
    for (auto &current : table.borders)
        if (current.horizontal == horizontal && current.row == row && current.column == column) {
            current.style = border;
            return;
        }
    table.borders.push_back({horizontal, row, column, border});
}
// Resolve one shared segment for export: an explicit edge wins, otherwise the
// table style's default (no line for the plain style).
CellBorder border_at(const Table &table, bool horizontal, std::size_t row, std::size_t column) {
    for (const auto &current : table.borders)
        if (current.horizontal == horizontal && current.row == row && current.column == column)
            return current.style;
    CellBorder result;
    if (table.properties.style == TableStyle::plain)
        result.line = BorderLine::none;
    return result;
}
} // namespace
// Rebuild unique owners from gridSpan/vMerge instead of copying continuation
// content into duplicate stories. Nested tables reuse ordinary story ownership.
ObjectId Reader::table(Node source, Twips available, std::size_t depth) {
    context.check();
    Table result{id(), 0, 0, {}};
    const auto properties = child(source, "tblPr");
    std::vector<Node> rows;
    for (auto node : source.children())
        if (is_word(node, "tr"))
            rows.push_back(node);
    known(source, "tblPr tblGrid tr", context, main_part);
    result.rows = rows.size();
    if (rows.empty() || rows.size() > 100000)
        throw std::invalid_argument("Invalid/excessive DOCX table rows");
    for (auto n : child(source, "tblGrid").children())
        if (is_word(n, "gridCol"))
            result.column_widths.push_back(integer(n, "w"));
    result.columns = result.column_widths.size();
    std::vector<std::vector<CellSource>> cells;
    for (auto row : rows) {
        cells.push_back(row_cells(row,context));
        std::size_t columns = 0;
        for (const auto& cell_source : cells.back()) {const auto cell=cell_source.node;
            {
                const auto span = integer(child(child(cell, "tcPr"), "gridSpan"), "val", 1);
                if (span < 1 || span > 64)
                    throw std::invalid_argument("Invalid DOCX cell span");
                columns += static_cast<std::size_t>(span);
            }
        }
        result.columns = std::max(result.columns, columns);
    }
    if (!result.columns || result.columns > 64 || result.rows > 4096 / result.columns)
        throw std::invalid_argument("DOCX table exceeds grid profile");
    if (result.column_widths.size() != result.columns ||
        std::any_of(result.column_widths.begin(), result.column_widths.end(),
                    [](auto width) { return width <= 0; })) {
        context.issue("missing-table-grid", main_part, "Grid widths were inferred from the containing extent",
                      DocxIssueKind::information);
        result.column_widths.assign(result.columns,
                                    std::max<Twips>(1, available / static_cast<Twips>(result.columns)));
    }
    const auto style_key = attr(child(properties, "tblStyle"), "val");
    const auto style_node = style_nodes.find(style_key);
    const auto style_name =
        style_node == style_nodes.end() ? std::string{} : attr(child(style_node->second, "name"), "val");
    const bool grid_style = style_key == "TableGrid" || style_name == "Table Grid";
    const bool plain_style =
        style_key == "TableNormal" || style_key == "NormalTable" || style_name == "Normal Table";
    result.properties.style = grid_style ? TableStyle::grid : TableStyle::plain;
    const bool custom_style=!style_key.empty() && !grid_style && !plain_style;
    std::vector<Node> table_styles;auto table_font=table_character.value_or(defaults.character);
    result.properties.cell_margins = {0, 108, 0, 108};
    // The basic table-style defaults are followed by direct table properties.
    std::set<std::string> seen;
    std::function<void(std::string)> defaults_for = [&](std::string key) {
        if (key.empty())
            return;
        if (!seen.insert(key).second || seen.size() > 64)
            throw std::invalid_argument("Cyclic/excessive DOCX table style");
        const auto found = style_nodes.find(key);
        if (found == style_nodes.end())
            return;
        defaults_for(attr(child(found->second, "basedOn"), "val"));
        result.properties.cell_margins = read_margins(child(child(found->second, "tblPr"), "tblCellMar"),
                                                      result.properties.cell_margins, context);
        table_styles.push_back(found->second);
        table_font=run_format(child(found->second,"rPr"),table_font);
    };
    defaults_for(style_key);
    result.properties.cell_margins =
        read_margins(child(properties, "tblCellMar"), result.properties.cell_margins, context);
    if (auto width = child(properties, "tblW")) {
        const auto type = attr(width, "type", "auto");
        if (type == "pct") {
            const auto v = integer(width, "w");
            if (v < 1 || v > 5000)
                context.issue("table-percent-range", main_part, std::to_string(v));
            else
                result.properties.relative_width = v * 2;
            if (compatibility_mode != 15)
                context.issue("table-percent-compatibility", main_part,
                              "Percentage table in compatibility mode " + std::to_string(compatibility_mode) +
                              "; only modern mode 15 measurement is supported");
        } else if (type != "auto" && type != "dxa" && type != "nil")
            context.issue("table-width-unit", main_part, type);
    }
    if (auto indent = child(properties, "tblInd")) {
        const auto v = integer(indent, "w");
        if (v < 0)
            context.issue("negative-table-indent", main_part, std::to_string(v));
        result.properties.left_indent = std::max(0, v);
    }
    if (auto alignment = child(properties, "jc")) {
        const auto v = attr(alignment, "val");
        result.properties.alignment = v == "center"                ? TableAlignment::center
                                      : v == "right" || v == "end" ? TableAlignment::right
                                                                   : TableAlignment::left;
    }
    if (auto rtl = child(properties, "bidiVisual"))
        result.properties.right_to_left = on(rtl);
    result.properties.title = attr(child(properties, "tblCaption"), "val");
    result.properties.description = attr(child(properties, "tblDescription"), "val");
    if (auto look = child(properties, "tblLook")) {
        auto flag = [&](const char *name, int bit, bool invert = false) {
            const auto text = attr(look, name);
            unsigned mask = 0;
            const auto raw = attr(look, "val", "0");
            const auto p = std::from_chars(raw.data(), raw.data() + raw.size(), mask, 16);
            if (p.ec != std::errc{})
                throw std::invalid_argument("Invalid DOCX table-look mask");
            const bool v = text.empty() ? (mask & bit) != 0 : text == "1" || text == "true";
            return invert ? !v : v;
        };
        auto &p = result.properties;
        p.header_row = flag("firstRow", 0x20);
        p.total_row = flag("lastRow", 0x40);
        p.first_column = flag("firstColumn", 0x80);
        p.last_column = flag("lastColumn", 0x100);
        p.banded_rows = flag("noHBand", 0x200, true);
        p.banded_columns = flag("noVBand", 0x400, true);
    }
    if(custom_style) {
        context.issue("table-style-resolved",main_part,"Table defaults and supported conditions materialized into cells and shared borders",DocxIssueKind::information);
    }
    // Word recomputes autofit widths while a document is edited. The saved grid holds the
    // last result, which the fixed-grid model keeps; only later content-based resizing is lost.
    if (attr(child(properties, "tblLayout"), "type", "autofit") != "fixed")
        context.issue("table-autofit", main_part,
                      "Content-based autofit is frozen to the saved grid widths", DocxIssueKind::information);
    if (auto position=child(properties,"tblpPr")) {
        if(attr(position,"horzAnchor","text")!="margin" || attr(position,"vertAnchor","text")!="margin" ||
           !attr(position,"tblpXSpec").empty() || !attr(position,"tblpYSpec").empty() || depth!=0)
            context.issue("floating-table",main_part,"Floating table requires numeric margin-relative body placement");
        else {
            TablePlacement placement;placement.x=integer(position,"tblpX");placement.y=integer(position,"tblpY");
            placement.distance_left=integer(position,"leftFromText",120);placement.distance_right=integer(position,"rightFromText",120);
            placement.distance_top=integer(position,"topFromText");placement.distance_bottom=integer(position,"bottomFromText");
            // Unsupported numeric placement is an explicit omission on opted-in
            // import, rather than an invalid canonical checkpoint later on.
            try {
                TableProperties probe;probe.placement=placement;validate_table_properties(probe);
                result.properties.placement=placement;
            } catch(const std::invalid_argument&) {
                context.issue("floating-table",main_part,"Floating table position/distances exceed the nonnegative bounded profile");
            }
        }
    }
    known(properties,
          "tblStyle tblpPr tblOverlap bidiVisual tblW jc tblInd tblBorders tblLayout tblCellMar tblLook "
          "tblCaption tblDescription",
          context, main_part);
    auto table_borders = child(properties, "tblBorders");
    auto default_border=[&](const char* side) {
        if(auto n=child(table_borders,side)) return n;
        for(auto n=table_styles.rbegin();n!=table_styles.rend();++n) if(auto value=child(child(child(*n,"tblPr"),"tblBorders"),side)) return value;
        return Node{};
    };
    for (std::size_t row = 0; row <= result.rows; ++row)
        for (std::size_t col = 0; col < result.columns; ++col)
            if (auto n = default_border(row == 0 ? "top" : row == result.rows ? "bottom" : "insideH"))
                edge(result, true, row, col, read_border(n, context));
    for (std::size_t row = 0; row < result.rows; ++row)
        for (std::size_t col = 0; col <= result.columns; ++col)
            if (auto n = default_border(col == 0                ? "left"
                                              : col == result.columns ? "right"
                                                                      : "insideV"))
                edge(result, false, row, col, read_border(n, context));
    std::vector<std::size_t> active(result.columns, static_cast<std::size_t>(-1));
    std::map<std::tuple<bool, std::size_t, std::size_t>, CellBorder> direct_edges;
    for (std::size_t row = 0; row < rows.size(); ++row) {
        context.check();
        auto tr = rows[row], pr = child(tr, "trPr");
        std::size_t column = 0;
        known(tr, "trPr tc sdt", context, main_part);
        TableRowHeight height;
        height.allow_split = !child(pr, "cantSplit") || !on(child(pr, "cantSplit"));
        if (auto h = child(pr, "trHeight")) {
            // Word treats an omitted rule with a positive height as atLeast.
            const auto rule = attr(h, "hRule", integer(h, "val") ? "atLeast" : "auto");
            if (rule == "exact" || rule == "atLeast") {
                height.rule = rule == "exact" ? RowHeightRule::exact : RowHeightRule::minimum;
                height.value = integer(h, "val");
            } else if (rule != "auto")
                context.issue("row-height-rule", main_part, rule);
        }
        result.row_heights.push_back(height);
        if (child(pr, "tblHeader") && on(child(pr, "tblHeader"))) {
            if (result.header_rows == row)
                ++result.header_rows;
            else
                context.issue("noncontiguous-table-headers", main_part,
                              "Header rows must form a leading prefix");
        }
        if (auto jc = child(pr, "jc")) {
            constexpr const char *names[]{"left", "center", "right"};
            if (attr(jc, "val") != names[static_cast<std::size_t>(result.properties.alignment)])
                context.issue("row-alignment", main_part, "Independent row alignment");
        }
        table_condition(pr,context);
        known(pr, "cantSplit trHeight tblHeader jc cnfStyle", context, main_part);
        auto next_active = std::vector<std::size_t>(result.columns, static_cast<std::size_t>(-1));
        for (const auto& cell_source : cells[row]) {const auto cell=cell_source.node;
            {
                const auto cp = child(cell, "tcPr");
                const auto columns = static_cast<std::size_t>(integer(child(cp, "gridSpan"), "val", 1));
                if (column + columns > result.columns)
                    throw std::invalid_argument("DOCX cell exceeds grid");
                const auto merge = child(cp, "vMerge");
                const auto continuation = merge && attr(merge, "val", "continue") == "continue";
                // Continuation cells contribute their physical outer border segments too.
                for (const auto *name : {"top", "right", "bottom", "left"})
                    if (auto n = child(child(cp, "tcBorders"), name)) {
                        const auto border = read_border(n, context);
                        const bool horizontal =
                            std::string_view(name) == "top" || std::string_view(name) == "bottom";
                        const auto line = horizontal
                                              ? row + (std::string_view(name) == "bottom" ? 1 : 0)
                                              : column + (std::string_view(name) == "right" ? columns : 0);
                        for (std::size_t offset = 0; offset < (horizontal ? columns : 1); ++offset) {
                            const auto key = std::make_tuple(horizontal, horizontal ? line : row,
                                                             horizontal ? column + offset : line);
                            if (const auto old = direct_edges.find(key);
                                old != direct_edges.end() && old->second != border)
                                context.issue("border-conflict", main_part,
                                              "Competing cell-border definitions");
                            direct_edges[key] = border;
                        }
                    }
                if (continuation) {
                    const auto owner = active[column];
                    if (owner == static_cast<std::size_t>(-1) || result.spans[owner].column != column ||
                        result.spans[owner].columns != columns)
                        throw std::invalid_argument("Unmatched DOCX vertical merge");
                    ++result.spans[owner].rows;
                    for (std::size_t c = column; c < column + columns; ++c) {
                        if (active[c] != owner)
                            throw std::invalid_argument("Mismatched DOCX merge coverage");
                        next_active[c] = owner;
                    }
                    // Continuation cells must not hide unrepresented source content.
                    std::function<bool(Node)> has_text = [&](Node n) {
                        if (is_word(n, "t") && *n.text().as_string())
                            return true;
                        for (auto child : n.children())
                            if (has_text(child))
                                return true;
                        return false;
                    };
                    if (has_text(cell))
                        context.issue("merged-continuation-content", main_part,
                                      "Nonempty continuation content is not a new owner");
                    column += columns;
                    continue;
                }
                auto cell_font=table_font;
                const auto layers=table_style_layers(table_styles,result,row,column,columns);
                for(auto layer:layers) {
                    cell_font=run_format(child(layer,"rPr"),cell_font);
                    if(is_word(layer,"tblStylePr")) {known(layer,"rPr tcPr tblPr",context,styles_part);known(child(layer,"tblPr"),"",context,styles_part);}
                    if(auto cell_properties=child(layer,"tcPr")) {
                        known(cell_properties,"tcBorders shd tcMar vAlign",context,styles_part);
                        for(const auto* name:{"top","right","bottom","left"}) if(auto border=child(child(cell_properties,"tcBorders"),name)) {
                            const bool horizontal=std::string_view(name)=="top" || std::string_view(name)=="bottom";
                            const auto line=horizontal ? row+(std::string_view(name)=="bottom") : column+(std::string_view(name)=="right" ? columns : 0);
                            for(std::size_t offset=0;offset<(horizontal ? columns : 1);++offset)
                                edge(result,horizontal,horizontal ? line : row,horizontal ? column+offset : line,read_border(border,context));
                        }
                    }
                }
                const auto story_id = id();
                Story source_story{story_id, StoryKind::table_cell, result.id, {}};source_story.control=cell_source.control;
                source_story.margins = result.properties.cell_margins;
                for(auto layer:layers) {
                    const auto cell_properties=child(layer,"tcPr");
                    if(auto margins=child(cell_properties,"tcMar")) {source_story.margins=read_margins(margins,source_story.margins,context);source_story.cell_options.inherit_margins=false;}
                    if(auto shade=child(cell_properties,"shd")) source_story.shading=read_shading(shade,context);
                    if(auto alignment=child(cell_properties,"vAlign")) {
                        const auto value=attr(alignment,"val");
                        if(value!="top" && value!="center" && value!="bottom") context.issue("cell-vertical-alignment",styles_part,value);
                        source_story.vertical_alignment=value=="center" ? CellVerticalAlignment::center : value=="bottom" ? CellVerticalAlignment::bottom : CellVerticalAlignment::top;
                    }
                }
                if (auto margins = child(cp, "tcMar")) {
                    source_story.margins = read_margins(margins, result.properties.cell_margins, context);
                    source_story.cell_options.inherit_margins = false;
                }
                if (auto alignment = child(cp, "vAlign")) {
                    const auto v = attr(alignment, "val");
                    source_story.vertical_alignment = v == "center"   ? CellVerticalAlignment::center
                                                      : v == "bottom" ? CellVerticalAlignment::bottom
                                                                      : CellVerticalAlignment::top;
                    if (v != "top" && v != "center" && v != "bottom")
                        context.issue("cell-vertical-alignment", main_part, v);
                }
                if (auto direction = child(cp, "textDirection")) {
                    const auto v = attr(direction, "val");
                    source_story.text_direction = v == "tbRl"   ? CellTextDirection::clockwise
                                                  : v == "btLr" ? CellTextDirection::counterclockwise
                                                                : CellTextDirection::horizontal;
                    if (v != "lrTb" && v != "tbRl" && v != "btLr")
                        context.issue("cell-text-direction", main_part, v);
                }
                if (auto nowrap = child(cp, "noWrap"))
                    source_story.cell_options.wrap_text = !on(nowrap);
                if (auto fit = child(cp, "tcFitText"))
                    source_story.cell_options.fit_text = on(fit);
                if (auto shade = child(cp, "shd"))
                    source_story.shading = read_shading(shade, context);
                table_condition(cp,context);
                known(cp, "tcW gridSpan vMerge tcBorders shd noWrap tcMar textDirection tcFitText vAlign cnfStyle",
                      context, main_part);
                const auto owner = result.cells.size();
                result.cells.push_back(story_id);
                result.spans.push_back({row, column, 1, columns});
                if (merge)
                    for (std::size_t c = column; c < column + columns; ++c)
                        next_active[c] = owner;
                const auto padding = cell_margins(result, source_story);
                const auto extent = std::accumulate(
                    result.column_widths.begin() + static_cast<std::ptrdiff_t>(column),
                    result.column_widths.begin() + static_cast<std::ptrdiff_t>(column + columns),
                    std::int64_t{});
                state.stories.push_back(std::move(source_story));
                const auto old_table_font=table_character;table_character=cell_font;
                story(cell, story_id, depth + 1,
                      std::max<Twips>(1, static_cast<Twips>(extent) - padding.left - padding.right));
                table_character=old_table_font;
                column += columns;
            }
        }
        if (column != result.columns) {
            context.issue("sparse-table-row", main_part, "Sparse rows require omitted-grid-cell representation");
            throw DocxUnsupported(context.issues);
        }
        active = std::move(next_active);
    }
    for (const auto &[key, border] : direct_edges)
        edge(result, std::get<0>(key), std::get<1>(key), std::get<2>(key), border);
    const bool spans = std::any_of(result.spans.begin(), result.spans.end(),
                                   [](const auto &span) { return span.rows != 1 || span.columns != 1; });
    if (spans && result.rows > 64) {
        context.issue("table-span-limits", main_part, "Merged tables currently require at most 64 rows");
        throw DocxUnsupported(context.issues);
    }
    if (!spans)
        result.spans.clear();
    const auto width_type = attr(child(properties, "tblW"), "type", "auto");
    // Only a fixed, automatic table that already fills this parent can use the
    // canonical equal-width shorthand. Autofit grids must retain their saved
    // physical widths, even when all columns happen to be equal.
    const auto automatic_width = (available - result.properties.left_indent) / static_cast<Twips>(result.columns);
    if (attr(child(properties, "tblLayout"), "type", "autofit") == "fixed" &&
        width_type == "auto" && !result.properties.relative_width &&
        std::all_of(result.column_widths.begin(), result.column_widths.end(),
                    [&](auto v) { return v == automatic_width; }))
        result.column_widths.clear();
    if(custom_style) result.properties.header_row=result.properties.total_row=result.properties.first_column=result.properties.last_column=result.properties.banded_rows=result.properties.banded_columns=false;
    validate_table_grid(result);
    validate_table_widths(result);
    validate_table_heights(result);
    validate_table_headers(result);
    const auto identity = result.id;
    state.tables.push_back(std::move(result));
    return identity;
}
// Serialize real table/cell XML, including empty vMerge continuation cells. A
// merged owner's source story is emitted exactly once, never as repeated text.
void Writer::table(Node parent, const Table &source, Twips available, std::size_t depth) {
    context.check();
    auto table = add(parent, "tbl"), pr = add(table, "tblPr");
    const auto &p = source.properties;
    if(p.placement) {
        const auto& position=*p.placement;auto floating=add(pr,"tblpPr");
        set(floating,"horzAnchor","margin");set(floating,"vertAnchor","margin");
        set(floating,"tblpX",position.x);set(floating,"tblpY",position.y);
        set(floating,"leftFromText",position.distance_left);set(floating,"rightFromText",position.distance_right);
        set(floating,"topFromText",position.distance_top);set(floating,"bottomFromText",position.distance_bottom);
        value(pr,"tblOverlap","never");
    }
    if (p.style != TableStyle::grid && p.style != TableStyle::plain)
        context.issue("conditional-table-style", context.part,
                      "Colored table presets require a later style profile");
    if (p.left_indent && p.alignment != TableAlignment::left)
        context.issue("aligned-table-indent", context.part,
                      "Word only retains a left indent on left-aligned tables");
    if (p.keep_together)
        context.issue("keep-whole-table", context.part, "Whole-table keep requires paragraph-chain mapping");
    value(pr, "tblStyle", p.style == TableStyle::plain ? "TableNormal" : "TableGrid");
    value(pr, "bidiVisual", p.right_to_left ? 1 : 0);
    std::vector<Twips> widths = source.column_widths;
    if (widths.empty())
        widths.assign(source.columns,
                      std::max<Twips>(1, static_cast<Twips>(detail::table_width_budget(source, available) / source.columns)));
    if (p.relative_width) {
        const auto total = std::accumulate(widths.begin(), widths.end(), std::int64_t{});
        const auto target = static_cast<std::int64_t>(detail::table_width_budget(source, available));
        for (auto &width : widths)
            width = std::max<Twips>(1, static_cast<Twips>(std::int64_t(width) * target / total));
    }
    auto width = add(pr, "tblW");
    if (p.relative_width) {
        if (p.relative_width % 2)
            context.issue("table-percent-precision", context.part,
                          "OOXML percentage resolution is 1/50 percent");
        set(width, "type", "pct");
        set(width, "w", p.relative_width / 2);
    } else {
        set(width, "type", source.column_widths.empty() ? "auto" : "dxa");
        set(width, "w",
            source.column_widths.empty() ? 0 : std::accumulate(widths.begin(), widths.end(), std::int64_t{}));
    }
    constexpr const char *alignments[]{"left", "center", "right"};
    value(pr, "jc", alignments[static_cast<std::size_t>(p.alignment)]);
    auto indent = add(pr, "tblInd");
    set(indent, "w", p.left_indent);
    set(indent, "type", "dxa");
    auto layout = add(pr, "tblLayout");
    set(layout, "type", "fixed");
    write_margins(add(pr, "tblCellMar"), p.cell_margins);
    auto look = add(pr, "tblLook");
    set(look, "firstRow", p.header_row ? 1 : 0);
    set(look, "lastRow", p.total_row ? 1 : 0);
    set(look, "firstColumn", p.first_column ? 1 : 0);
    set(look, "lastColumn", p.last_column ? 1 : 0);
    set(look, "noHBand", p.banded_rows ? 0 : 1);
    set(look, "noVBand", p.banded_columns ? 0 : 1);
    if (!p.title.empty())
        value(pr, "tblCaption", p.title);
    if (!p.description.empty())
        value(pr, "tblDescription", p.description);
    auto grid = add(table, "tblGrid");
    for (auto w : widths)
        set(add(grid, "gridCol"), "w", w);
    for (std::size_t row = 0; row < source.rows; ++row) {
        context.check();
        auto tr = add(table, "tr"), rp = add(tr, "trPr");
        const auto height = table_row_height(source, row);
        value(rp, "cantSplit", height.allow_split ? 0 : 1);
        if (height.rule != RowHeightRule::automatic) {
            auto h = add(rp, "trHeight");
            set(h, "val", height.value);
            set(h, "hRule", height.rule == RowHeightRule::exact ? "exact" : "atLeast");
        }
        if (row < source.header_rows)
            value(rp, "tblHeader", 1);
        for (std::size_t column = 0; column < source.columns;) {
            const auto owner = table_cell_at(source, row, column);
            const auto position = table_cell_address(source, owner).value();
            const auto &cell = find_story(*state, owner);
            auto cell_parent=cell.control && position.row==row ? write_control(tr,*cell.control) : tr;
            auto tc = add(cell_parent, "tc"), cp = add(tc, "tcPr");
            auto preferred = add(cp, "tcW");
            const auto extent = std::accumulate(
                widths.begin() + static_cast<std::ptrdiff_t>(column),
                widths.begin() + static_cast<std::ptrdiff_t>(column + position.columns), std::int64_t{});
            set(preferred, "type", "dxa");
            set(preferred, "w", extent);
            if (position.columns > 1)
                value(cp, "gridSpan", static_cast<std::int64_t>(position.columns));
            if (position.rows > 1)
                value(cp, "vMerge", position.row == row ? "restart" : "continue");
            auto borders = add(cp, "tcBorders");
            for (const auto *name : {"top", "left", "bottom", "right"}) {
                if (std::string_view(name) == "top" && row != position.row)
                    continue;
                if (std::string_view(name) == "bottom" && row + 1 != position.row + position.rows)
                    continue;
                const bool horizontal = std::string_view(name) == "top" || std::string_view(name) == "bottom";
                const auto line = horizontal
                                      ? row + (std::string_view(name) == "bottom" ? 1 : 0)
                                      : column + (std::string_view(name) == "right" ? position.columns : 0);
                const auto first =
                    border_at(source, horizontal, horizontal ? line : row, horizontal ? column : line);
                for (std::size_t offset = 1; offset < (horizontal ? position.columns : 1); ++offset)
                    if (border_at(source, true, line, column + offset) != first)
                        context.issue("nonuniform-span-border", context.part,
                                      "Different unit borders on one merged cell edge");
                write_border(borders, name, first, context);
            }
            write_shading(cp, cell.shading);
            value(cp, "noWrap", cell.cell_options.wrap_text ? 0 : 1);
            if (!cell.cell_options.inherit_margins)
                write_margins(add(cp, "tcMar"), cell.margins);
            if (cell.text_direction != CellTextDirection::horizontal)
                value(cp, "textDirection",
                      cell.text_direction == CellTextDirection::clockwise ? "tbRl" : "btLr");
            value(cp, "tcFitText", cell.cell_options.fit_text ? 1 : 0);
            constexpr const char *valign[]{"top", "center", "bottom"};
            value(cp, "vAlign", valign[static_cast<std::size_t>(cell.vertical_alignment)]);
            if (position.row == row)
                story(tc, owner,
                      std::max<Twips>(1, static_cast<Twips>(extent) - cell_margins(source, cell).left -
                                             cell_margins(source, cell).right),
                      depth + 1);
            else
                add(tc, "p");
            column += position.columns;
        }
    }
}
} // namespace turjan::docx
