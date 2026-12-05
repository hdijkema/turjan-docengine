// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"

namespace turjan::detail {
// Measured body band; vertical spans and nested rectangles remain indivisible.
struct TableRow {
    double height=0;
    std::vector<LineBox> lines;
    std::vector<LayoutCell> cells;
    std::vector<LayoutRow> rows;
};
struct TableFragments {
    bool next_page=false;
    std::vector<TableRow> pieces;
};
// Pure bounded profile: opt-in, non-header, one logical row, top-aligned
// horizontal direct paragraphs, auto/minimum height. Exact/nested/vertical-span/
// rotated/aligned rows retain intact flow. Cell keep chains use feasible
// first fragments and relax impossible links on a fresh body. No source mutation.
bool can_split_row(const DocumentState& document,const Table& table,const TableRow& row,double capacity);
// Minimum first fragment shared by header and preceding-paragraph reservation.
// Falls back to intact height outside the supported profile. Throws when one
// line plus margins cannot fit a fresh page. Cancellation propagates unchanged.
double row_start_height(const DocumentState& document,const Table& table,const TableRow& row,double capacity,std::stop_token stop);
// Copy shaped lines into per-cell continuations without reshaping or slicing a
// line. Each active cell consumes its own prefix; short cells get caret-only
// continuation geometry. next_page requests moving before the first piece.
// Capacities are page body minus headers; valid measured supported row required.
TableFragments split_row(const DocumentState& document,const Table& table,const TableRow& row,double first_capacity,double capacity,std::stop_token stop);
}
