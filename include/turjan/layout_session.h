// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/layout.h"

namespace turjan {
// goal: Share one background layout worker between independent native views.
// pre: Construct, poll, replace fonts and destroy on the Document owner thread.
//      Layout options remain fixed; explicit font resources may be replaced.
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
    // Replace explicit resources on the owner thread without replacing views or
    // document/history. Each worker job retains immutable shared fonts; old jobs
    // cannot publish after this call. Invalid/duplicate bindings leave state intact.
    void set_fonts(std::vector<FontBinding> fonts);
    // Owner-thread synchronous preflight against the session's immutable font/options
    // generation. Does not publish a result, edit the document or queue a worker job.
    // Reuses a private copy of published natural measurements when available;
    // graph validation and complete pagination still run. Otherwise measures cold.
    LayoutResult preview(Snapshot candidate) const;
    // Retain explicit immutable resources for synchronous intrinsic-width commands.
    std::shared_ptr<const std::vector<FontBinding>> font_bindings() const;
private:
    struct Data;
    std::unique_ptr<Data> data_;
    Connection connection_; // Disconnect before data_/worker destruction.
};
} // namespace turjan
