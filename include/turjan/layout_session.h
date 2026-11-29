// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"

namespace turjan {
// goal: Share one background layout worker between independent native views.
// pre: Construct, poll and destroy on the Document owner thread. Fonts/options
//      remain fixed for this session; create another session to replace them.
// result: Latest immutable result or error for the current snapshot only.
// internals: Observe commits, cancel obsolete work and replace a single pending
//            snapshot. Worker calls no Document mutation or GUI; destruction joins.
class LayoutSession {
public:
    LayoutSession(std::shared_ptr<Document> document, std::vector<FontBinding> fonts,
                  LayoutOptions options = {});
    ~LayoutSession();
    LayoutSession(const LayoutSession&) = delete;
    LayoutSession& operator=(const LayoutSession&) = delete;
    std::shared_ptr<Document> document() const noexcept;
    // Null while pending/failed; a preceding revision is never returned as current.
    std::shared_ptr<const LayoutResult> result() const;
    std::string error() const;
private:
    struct Data;
    std::unique_ptr<Data> data_;
    Connection connection_; // Disconnect before data_/worker destruction.
};
} // namespace turjan
