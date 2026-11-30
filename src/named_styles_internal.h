// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
namespace turjan::detail {
// Full graph validation checks definition chains and linked resolved caches.
void validate_named_styles(const DocumentState& state);
}
