// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <memory>

namespace turjan::detail {
// Source-local ranges survive value copies and concatenation without borrowed
// pointers. A unit is one direct line or a nested band/derived fragment.
struct GeometryRange { std::size_t first=0,count=0; };
struct TableRow;
struct CellUnit {
    StoryId story;
    Block block;
    double top,height;
    GeometryRange lines,cells,rows;
    double space_before=0,space_after=0; // Effective paragraph spacing, before fragmenting.
    std::size_t row=0; // First logical row of a nested band; unused for paragraphs.
    std::shared_ptr<const TableRow> nested; // Natural child band, including its own units; worker-local, acyclic.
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
// Pure bounded profiles: opt-in non-header horizontal cell flow with per-piece vertical alignment.
// Single rows and connected spans split between whole units; all connected
// rows must opt in. Flexible minimum heights may span pages. Exact/rotated
// outer flows stay intact.
// Oversized opted-in child bands recurse after ancestor margins/headers reserve space. Keep chains use feasible
// first fragments and relax impossible links on a fresh body. No source mutation.
bool can_split_row(const DocumentState& document,const Table& table,const TableRow& row,double capacity);
// Minimum first fragment shared by header and preceding-paragraph reservation.
// Falls back to intact height outside the supported profile. Throws when one
// line plus margins cannot fit a fresh page. Cancellation propagates unchanged.
double row_start_height(const DocumentState& document,const Table& table,const TableRow& row,double capacity,std::stop_token stop);
// Translate retained line geometry, including quarter-turn reference frames.
void shift_line(LineBox& line,double dy);
// Copy measured units into per-cell continuations without reshaping or slicing a
// line. Span pages retain logical row identity and persistent owner cursors. Short cells get caret-only
// continuation geometry. next_page requests moving before the first piece.
// Capacities are page body minus headers; valid measured supported row required.
TableFragments split_row(const DocumentState& document,const Table& table,const TableRow& row,double first_capacity,double capacity,std::stop_token stop);
}
