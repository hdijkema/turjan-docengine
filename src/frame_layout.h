// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <unordered_map>
namespace turjan::detail {
using FramePages=std::unordered_map<ObjectId,std::size_t>;
// Derived origin in physical page coordinates. Margin-relative frames follow the
// page margins; ordinary paragraph/header geometry keeps its historical meaning.
LayoutPoint frame_origin(const FrameGeometry&,const PageSetup&,double paragraph_top);
// Resolve each margin frame's anchor into its actual body occurrence. No source
// mutation; the next immutable pagination trial seeds these page-local exclusions.
FramePages margin_frame_pages(const LayoutResult&);
}
