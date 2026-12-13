// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/layout_session.h"
#include "paragraph_cache.h"
#include "layout_patch.h"
#include "layout_flow.h"
#include <condition_variable>
#include <mutex>

namespace turjan {
struct LayoutSession::Data {
    std::shared_ptr<Document> document;
    std::shared_ptr<const std::vector<FontBinding>> fonts;
    LayoutOptions options;
    mutable std::mutex mutex;
    std::condition_variable condition;
    Snapshot pending;
    std::shared_ptr<const LayoutResult> ready;
    std::shared_ptr<const detail::ParagraphLocations> locations;
    std::string failure;
    std::stop_source cancellation;
    bool shutdown = false;
    std::uint64_t generation = 0;
    std::thread::id owner = std::this_thread::get_id();
    std::jthread worker; // Last member: join before shared worker state disappears.

    // Replacing one slot coalesces edits without unbounded work queues.
    void request(Snapshot snapshot) {
        std::lock_guard lock(mutex);
        cancellation.request_stop();
        ++generation;
        pending = std::move(snapshot);
        ready.reset();
        failure.clear();
        condition.notify_one();
    }

    // Controlled text commits can publish exact current geometry on the owner
    // thread. Other changes still coalesce/cancel through the background worker.
    void changed(const Change& change) {
        std::shared_ptr<const LayoutResult> previous;
        std::shared_ptr<const detail::ParagraphLocations> positions;
        std::shared_ptr<const std::vector<FontBinding>> resources;
        {std::lock_guard lock(mutex);previous=ready;positions=locations;resources=fonts;}
        if(change.inline_text && previous && positions && previous->document==change.before) {
            try {
                auto result=detail::patch_paragraph(*previous,change.after,change.inline_text,*resources,*positions);
                if(result) {
                    std::lock_guard lock(mutex);cancellation.request_stop();++generation;pending.reset();
                    ready=std::move(result);failure.clear();return;
                }
            } catch(const std::exception&) { /* General worker reports resource/measurement failures. */ }
        }
        request(change.after);
    }

    // Each job retains immutable inputs. Snapshot and resource generation guard
    // publication, including resource changes without a new authored revision.
    void run() {
        detail::ParagraphCache cache;std::shared_ptr<const std::vector<FontBinding>> cached_fonts;
        for (;;) {
            Snapshot input;
            std::stop_token stop;
            std::shared_ptr<const std::vector<FontBinding>> job_fonts;
            std::uint64_t job_generation = 0;
            {
                std::unique_lock lock(mutex);
                condition.wait(lock, [&] { return shutdown || bool(pending); });
                if (shutdown) return;
                input = std::move(pending);
                cancellation = std::stop_source{};
                stop = cancellation.get_token();
                job_fonts = fonts;
                job_generation = generation;
            }
            std::shared_ptr<const LayoutResult> output;
            std::shared_ptr<const detail::ParagraphLocations> positions;
            std::string error;
            try {
                if(cached_fonts!=job_fonts) {cache.clear();cached_fonts=job_fonts;}
                output=std::make_shared<LayoutResult>(detail::layout_document_cached(input,*job_fonts,options,stop,cache));
                positions=detail::paragraph_locations(*output);
            }
            catch (const LayoutCancelled&) { continue; }
            catch (const std::exception& e) { error = e.what(); }
            catch (...) { error = "Unknown layout failure"; }
            std::lock_guard lock(mutex);
            if (shutdown) return;
            if (!stop.stop_requested() && job_generation == generation && input == document->snapshot()) {
                ready = std::move(output);
                locations=std::move(positions);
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
    data_->fonts = std::make_shared<const std::vector<FontBinding>>(std::move(fonts));
    data_->options = std::move(options);
    connection_ = data_->document->observe([](void* context, const Change& change) noexcept {
        auto& data = *static_cast<Data*>(context);
        // Request changes only shared_ptr/string state; observer exceptions cannot
        // escape a committed document. Mutex failure is not recoverable here.
        data.changed(change);
    }, data_.get());
    data_->request(data_->document->snapshot());
    data_->worker = std::jthread([data = data_.get()] { data->run(); });
}
LayoutSession::~LayoutSession() = default;
std::shared_ptr<const std::vector<FontBinding>> LayoutSession::font_bindings() const {
    if(std::this_thread::get_id()!=data_->owner) throw std::logic_error("Fonts require the layout owner thread");
    std::lock_guard lock(data_->mutex); return data_->fonts;
}
// Copy immutable resources/measurements under the short mutex. A private cache
// rebinds exact candidate owners; worker state is never read or mutated here.
LayoutResult LayoutSession::preview(Snapshot candidate) const {
    if(std::this_thread::get_id()!=data_->owner) throw std::logic_error("Preview requires the layout owner thread");
    std::shared_ptr<const std::vector<FontBinding>> fonts;
    std::shared_ptr<const detail::ParagraphCache> measurements;
    { std::lock_guard lock(data_->mutex); fonts=data_->fonts;
      if(data_->ready && data_->ready->flow) measurements=data_->ready->flow->measurements; }
    if(measurements) {
        auto cache=*measurements;
        cache.admit_detached(candidate);
        return detail::layout_document_cached(std::move(candidate),*fonts,data_->options,{},cache);
    }
    return layout_document(std::move(candidate),*fonts,data_->options);
}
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
// A resource generation is independent of authored revision; retain both guards.
void LayoutSession::set_fonts(std::vector<FontBinding> fonts) {
    if (std::this_thread::get_id() != data_->owner) throw std::logic_error("Font resources require the layout owner thread");
    if (fonts.empty()) throw std::invalid_argument("Font resources must not be empty");
    for (std::size_t i = 0; i < fonts.size(); ++i) {
        if (fonts[i].family.empty() || fonts[i].faces.empty()) throw std::invalid_argument("Empty font binding");
        for (std::size_t j = 0; j < i; ++j)
            if (fonts[i].family == fonts[j].family && fonts[i].bold == fonts[j].bold && fonts[i].italic == fonts[j].italic)
                throw std::invalid_argument("Ambiguous font binding");
    }
    auto resources = std::make_shared<const std::vector<FontBinding>>(std::move(fonts));
    std::lock_guard lock(data_->mutex);
    data_->cancellation.request_stop();
    ++data_->generation;
    data_->fonts = std::move(resources);
    data_->pending = data_->document->snapshot();
    data_->ready.reset(); data_->failure.clear();
    data_->condition.notify_one();
}
} // namespace turjan
