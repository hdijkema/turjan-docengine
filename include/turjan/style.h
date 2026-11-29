// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include <cstdint>
#include <string>
#include <vector>

namespace turjan {

// Authored dimensions: 1/1440 inch, independent of screen pixels and zoom.
using Twips = std::int32_t;
enum class Alignment { left, center, right, justified };
enum class StyleOrigin { document_default, named_style, direct };

struct CharacterStyle {
    std::string family = "Liberation Serif";
    Twips size = 220; // 11 pt. Actual font resolution belongs to layout.
    bool bold = false;
    bool italic = false;
    bool operator==(const CharacterStyle&) const = default;
};

struct ParagraphLayout {
    Alignment alignment = Alignment::left;
    Twips space_before = 0;
    Twips space_after = 0;
    Twips left_indent = 0;
    Twips right_indent = 0;
    Twips first_line_indent = 0; // May be negative (hanging indent).
    std::vector<Twips> tabs; // Strictly increasing, positive, left-aligned stops.
    bool page_break_before = false;
    bool operator==(const ParagraphLayout&) const = default;
};

// Resolved whole-paragraph style, not yet a cascading stylesheet or styled runs.
// Provenance applies to each complete character/layout group, never falsely to
// individual inherited properties. Named styles are copied values in this version.
struct ParagraphStyle {
    std::string name = "Normal";
    CharacterStyle character;
    ParagraphLayout layout;
    StyleOrigin character_origin = StyleOrigin::document_default;
    StyleOrigin layout_origin = StyleOrigin::document_default;
    bool operator==(const ParagraphStyle&) const = default;
};

struct PageSetup {
    Twips width = 11906; // Rounded A4 dimensions.
    Twips height = 16838;
    Twips margin_left = 1440;
    Twips margin_right = 1440;
    Twips margin_top = 1440;
    Twips margin_bottom = 1440;
    bool operator==(const PageSetup&) const = default;
};

// goal: Reject unusable authored style/page inputs before draft publication.
// result: No mutation; invalid_argument for empty names, invalid dimensions,
//         unordered tabs, invalid enum values or an empty page body.
// internals: validate_style checks font/layout groups; validate_page checks sums
//            in widened arithmetic. Neither resolves fonts nor computes layout.
void validate_style(const ParagraphStyle& style);
void validate_page(const PageSetup& page);

} // namespace turjan
