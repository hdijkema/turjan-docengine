// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
namespace turjan::detail {
// Validate definition patterns and all paragraph references; no mutation.
void validate_numbering(const DocumentState& state);
}
