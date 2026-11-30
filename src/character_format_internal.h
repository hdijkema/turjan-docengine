// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
namespace turjan::detail {
// Canonical span maps used by the text primitives. Original paragraphs are not
// mutated; callers install the returned vector in the same COW draft as text.
std::vector<CharacterSpan> compact_characters(const std::vector<CharacterSpan>& spans, const CharacterStyle& base);
std::vector<CharacterSpan> slice_characters(const Paragraph& paragraph, std::size_t first, std::size_t last, const CharacterStyle& base);
std::vector<CharacterSpan> insert_characters(const Paragraph& paragraph, std::size_t at, std::size_t count);
std::vector<CharacterSpan> erase_characters(const Paragraph& paragraph, std::size_t first, std::size_t last);
std::vector<CharacterSpan> join_characters(const Paragraph& first, const Paragraph& second);
}
