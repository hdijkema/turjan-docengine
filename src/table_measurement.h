// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/structure.h"

namespace turjan::detail {
// Budget before preferred-column fitting/minima. Modern percentage widths use
// the complete containing text extent; indentation changes placement, not basis.
// Physical/automatic tables reserve the left indent before fitting to the parent.
inline double table_width_budget(const Table& table, double parent_width) noexcept {
    if (table.properties.relative_width)
        return parent_width * table.properties.relative_width / 10000.;
    return parent_width - (table.properties.alignment == TableAlignment::left ? table.properties.left_indent : 0);
}
} // namespace turjan::detail
