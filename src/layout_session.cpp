// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/layout_session.h"
#include <condition_variable>
#include <mutex>

namespace turjan {
struct LayoutSession::Data {
    std::shared_ptr<Document> document;
    std::vector<FontBinding> fonts;
    LayoutOptions options;
    mutable std::mutex mutex;
    std::condition_variable condition;
    Snapshot pending;
    std::shared_ptr<const LayoutResult> ready;
    std::string failure;
    std::stop_source cancellation;
    bool shutdown = false;
    std::jthread worker; // Last member: join before shared worker state disappears.

    // Replacing one slot coalesces edits without unbounded work queues.
    void request(Snapshot snapshot) {
        std::lock_guard lock(mutex);
        cancellation.request_stop();
        pending = std::move(snapshot);
        ready.reset();
        failure.clear();
        condition.notify_one();
    }

    // Each job retains immutable inputs. Publication is guarded by snapshot identity,
    // so completed obsolete results cannot replace a newer pending revision.
    void run() {
        for (;;) {
            Snapshot input;
            std::stop_token stop;
            {
                std::unique_lock lock(mutex);
                condition.wait(lock, [&] { return shutdown || bool(pending); });
                if (shutdown) return;
                input = std::move(pending);
                cancellation = std::stop_source{};
                stop = cancellation.get_token();
            }
            std::shared_ptr<const LayoutResult> output;
            std::string error;
            try { output = std::make_shared<LayoutResult>(layout_document(input, fonts, options, stop)); }
            catch (const LayoutCancelled&) { continue; }
            catch (const std::exception& e) { error = e.what(); }
            catch (...) { error = "Unknown layout failure"; }
            std::lock_guard lock(mutex);
            if (shutdown) return;
            if (!stop.stop_requested() && input == document->snapshot()) {
                ready = std::move(output);
                failure = std::move(error);
            }
        }
    }

    // Wake even an idle worker and join before any synchronization state expires.
    ~Data() {
        {
            std::lock_guard lock(mutex);
            shutdown = true;
            cancellation.request_stop();
        }
        condition.notify_one();
        // jthread's destructor joins while the preceding members still exist.
    }
};

// Subscribe before starting the worker; construction occurs on the owner thread.
LayoutSession::LayoutSession(std::shared_ptr<Document> document, std::vector<FontBinding> fonts, LayoutOptions options)
    : data_(std::make_unique<Data>()) {
    if (!document) throw std::invalid_argument("Layout session requires a document");
    data_->document = std::move(document);
    data_->fonts = std::move(fonts);
    data_->options = std::move(options);
    connection_ = data_->document->observe([](void* context, const Change& change) noexcept {
        auto& data = *static_cast<Data*>(context);
        // Request changes only shared_ptr/string state; observer exceptions cannot
        // escape a committed document. Mutex failure is not recoverable here.
        data.request(change.after);
    }, data_.get());
    data_->request(data_->document->snapshot());
    data_->worker = std::jthread([data = data_.get()] { data->run(); });
}
LayoutSession::~LayoutSession() = default;
std::shared_ptr<Document> LayoutSession::document() const noexcept { return data_->document; }

// Polling is nonblocking except the short publication mutex, never a worker join.
std::shared_ptr<const LayoutResult> LayoutSession::result() const {
    std::lock_guard lock(data_->mutex);
    if (data_->ready && data_->ready->document == data_->document->snapshot()) return data_->ready;
    return {};
}
std::string LayoutSession::error() const {
    std::lock_guard lock(data_->mutex);
    return data_->failure;
}
} // namespace turjan
