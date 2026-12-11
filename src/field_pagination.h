// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"
#include <unordered_map>
namespace turjan::detail {
// Project bookmark-page fields from final retained source placement. Borrow only
// this immutable result; missing targets/geometry reject rather than using caches.
std::unordered_map<FieldId,std::string> bookmark_page_values(const LayoutResult& result);
}
