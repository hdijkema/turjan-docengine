// SPDX-License-Identifier: LGPL-3.0-or-later
#include "document_index.h"
namespace turjan::detail {
struct DocumentIndex {
    const DocumentState* owner;
    std::weak_ptr<const DocumentState> lifetime; // Address equality alone cannot reject allocator address reuse.
    std::shared_ptr<const RegistryPositions> positions;
};
namespace {
// Verify topology before sharing maps between history revisions.
bool matches(const RegistryPositions& index,const DocumentState& state) {
    if(index.paragraphs.size()!=state.paragraphs.size() || index.stories.size()!=state.stories.size() || index.tables.size()!=state.tables.size() || index.objects.size()!=state.objects.size()) return false;
    auto positioned=[](const auto& map,ObjectId id,std::size_t n) {const auto at=map.find(id);return at!=map.end() && at->second==n;};
    for(std::size_t n=0;n<state.paragraphs.size();++n) if(!positioned(index.paragraphs,state.paragraphs[n]->id,n)) return false;
    for(std::size_t n=0;n<state.tables.size();++n) if(!positioned(index.tables,state.tables[n].id,n)) return false;
    for(std::size_t n=0;n<state.objects.size();++n) if(!positioned(index.objects,state.objects[n].id,n)) return false;
    for(std::size_t n=0;n<state.stories.size();++n) {
        const auto& story=state.stories[n];if(!positioned(index.stories,story.id,n)) return false;
        for(std::size_t position=0;position<story.blocks.size();++position) {
            const auto& block=story.blocks[position];if(block.kind!=BlockKind::paragraph) continue;
            const auto at=index.membership.find(block.id);if(at==index.membership.end() || at->second!=story.id || !positioned(index.blocks,block.id,position)) return false;
        }
    }
    return true;
}
}
// Publication owns the only mutation; no worker lazily installs an index.
void index_document(const std::shared_ptr<DocumentState>& owner) {
    auto& state=*owner;
    std::shared_ptr<const RegistryPositions> positions;
    if(state.lookup_ && matches(*state.lookup_->positions,state)) positions=state.lookup_->positions;
    else {
        auto index=std::make_shared<RegistryPositions>();
        for(std::size_t n=0;n<state.paragraphs.size();++n) index->paragraphs.emplace(state.paragraphs[n]->id,n);
        for(std::size_t n=0;n<state.tables.size();++n) index->tables.emplace(state.tables[n].id,n);
        for(std::size_t n=0;n<state.objects.size();++n) index->objects.emplace(state.objects[n].id,n);
        for(std::size_t n=0;n<state.stories.size();++n) {
            const auto& story=state.stories[n];index->stories.emplace(story.id,n);
            for(std::size_t position=0;position<story.blocks.size();++position) if(story.blocks[position].kind==BlockKind::paragraph) {
                index->membership.emplace(story.blocks[position].id,story.id);index->blocks.emplace(story.blocks[position].id,position);
            }
        }
        positions=std::move(index);
    }
    state.lookup_=std::make_shared<const DocumentIndex>(DocumentIndex{&state,owner,std::move(positions)});
}
const RegistryPositions* document_index(const DocumentState& state) {
    return state.lookup_ && state.lookup_->owner==&state && !state.lookup_->lifetime.expired() ? state.lookup_->positions.get() : nullptr;
}
// Only Document::replace_inline reaches this path: identities/order/ownership
// cannot change, so the existing immutable maps need no whole-registry scan.
void index_text_document(const std::shared_ptr<DocumentState>& owner,const DocumentState& before) {
    if(!document_index(before)) throw std::logic_error("Text publication requires a sealed source");
    owner->lookup_=std::make_shared<const DocumentIndex>(DocumentIndex{owner.get(),owner,before.lookup_->positions});
}
}
