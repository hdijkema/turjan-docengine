// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"

namespace turjan::detail {
// Source-local ranges survive value copies and concatenation without borrowed
// pointers. A unit is one direct line or one intact nested row band.
struct GeometryRange { std::size_t first=0,count=0; };
struct CellUnit {
    StoryId story;
    Block block;
    double top,height;
    GeometryRange lines,cells,rows;
    std::size_t row=0; // First logical row of a nested band; unused for paragraphs.
};
// Measured body band. Nested geometry is flat, with direct-cell unit ownership.
struct TableRow {
    double height=0;
    std::vector<LineBox> lines;
    std::vector<LayoutCell> cells;
    std::vector<LayoutRow> rows;
    std::vector<CellUnit> units;
};
struct TableFragments {
    bool next_page=false;
    std::vector<TableRow> pieces;
};
// Pure bounded profile: opt-in, non-header, one logical row, top-aligned
// horizontal paragraphs/intact nested bands, auto/minimum height. Exact outer
// rows, vertical outer spans and rotated/aligned outer cells stay intact.
// Nested bands plus their repeat headers must fit a fresh cell. Keep chains use feasible
// first fragments and relax impossible links on a fresh body. No source mutation.
bool can_split_row(const DocumentState& document,const Table& table,const TableRow& row,double capacity);
// Minimum first fragment shared by header and preceding-paragraph reservation.
// Falls back to intact height outside the supported profile. Throws when one
// line plus margins cannot fit a fresh page. Cancellation propagates unchanged.
double row_start_height(const DocumentState& document,const Table& table,const TableRow& row,double capacity,std::stop_token stop);
// Translate retained line geometry, including quarter-turn reference frames.
void shift_line(LineBox& line,double dy);
// Copy measured units into per-cell continuations without reshaping or slicing a
// line. Each active cell consumes its own prefix; short cells get caret-only
// continuation geometry. next_page requests moving before the first piece.
// Capacities are page body minus headers; valid measured supported row required.
TableFragments split_row(const DocumentState& document,const Table& table,const TableRow& row,double first_capacity,double capacity,std::stop_token stop);
}
