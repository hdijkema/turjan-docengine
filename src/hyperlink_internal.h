// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
namespace turjan::detail {
// Owned semantic ranges projected with the same COW text primitive as characters.
std::vector<HyperlinkSpan> compact_hyperlinks(const std::vector<HyperlinkSpan>&);
std::vector<HyperlinkSpan> slice_hyperlinks(const Paragraph&,std::size_t first,std::size_t last);
std::vector<HyperlinkSpan> insert_hyperlinks(const Paragraph&,std::size_t at,std::size_t count);
std::vector<HyperlinkSpan> erase_hyperlinks(const Paragraph&,std::size_t first,std::size_t last);
std::vector<HyperlinkSpan> join_hyperlinks(const Paragraph&,const Paragraph&);
}
