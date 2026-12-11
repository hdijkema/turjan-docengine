// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "page_stories.h"
namespace turjan::detail {
// Wrap a standalone scalar field's display through the ordinary paragraph shaper,
// retaining one atomic canonical source slot across all visual fragments.
std::optional<std::vector<LineBox>> standalone_field_lines(const Paragraph& paragraph,
    const std::vector<FontBinding>& fonts,const LayoutOptions& options,double origin,double width,
    std::vector<LayoutIssue>& issues,std::stop_token stop,const CellOptions* cell,const NoteFlow* notes);
}
