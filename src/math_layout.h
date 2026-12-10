// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
namespace turjan::detail {
struct MathBox {
    std::vector<PlacedRun> runs;
    std::vector<InlineRule> rules;
    double width=0,ascent=0,descent=0;
};
// Bounded canonical expression + explicitly resolved regular mathematical face.
// Result owns shaped glyphs; all geometry is twips relative to a common baseline.
MathBox shape_math(const MathNode& node,const FontBinding& font,CharacterStyle style);
}
