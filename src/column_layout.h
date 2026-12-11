// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <functional>

namespace turjan::detail {
struct ColumnBalance {std::size_t page;double height;};
// Reuse the ordinary paginator for a bounded final-page height search. Source,
// previous physical-page capacity and paragraph shaping policy remain unchanged.
LayoutResult balanced_columns(Snapshot source,const std::function<LayoutResult(std::optional<ColumnBalance>)>& pass);
// Translate all retained horizontal glyph/caret/clip geometry together.
void shift_column_line(LineBox& line,double dx);
}
