// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include "note_layout.h"
namespace turjan::detail {
// Complete flow state at a body-block boundary in the ordinary one-column
// profile. No active notes/floats/columns/section transitions are admitted.
struct FlowPoint {
    std::size_t page=0,lines=0,cells=0,rows=0;
    double y=0;
};
struct LayoutFlow {
    std::shared_ptr<const ParagraphCache> measurements;
    Snapshot picture_owner; // Retains borrowed immutable inline image objects.
    std::unordered_map<ParagraphId,std::unordered_map<std::size_t,const AnchoredObject*>> pictures;
    std::shared_ptr<const std::vector<ParagraphSpacing>> spacing;
    std::vector<FlowPoint> points;
};
// Trusted inline text commits only. Return null if no safe restart/convergence
// is reached within the bounded synchronous work allowance.
std::shared_ptr<const LayoutResult> reflow_inline(const LayoutResult&,Snapshot,ParagraphId,const std::vector<FontBinding>&);
}
