// SPDX-License-Identifier: LGPL-3.0-or-later
#include "numbering_internal.h"
#include <algorithm>
#include <unordered_map>
#include <unordered_set>
namespace turjan {
namespace {
// Keep this first profile explicit; hierarchical placeholders need a later model.
void validate(const ListDefinition& list) {
    if((list.kind!=ListKind::decimal && list.kind!=ListKind::bullet) || !list.start || list.start>1000000000 ||
       list.pattern.empty() || list.pattern.size()>64 || std::any_of(list.pattern.begin(),list.pattern.end(),[](unsigned char c) { return c<32 || c==127; }))
        throw std::invalid_argument("Invalid single-level list definition");
    (void)grapheme_boundaries(list.pattern);
    auto literal=list.pattern;
    if(list.kind==ListKind::decimal) {
        const auto token=literal.find("%1");
        if(token==literal.npos) throw std::invalid_argument("Decimal list needs one %1 placeholder");
        literal.erase(token,2);
    }
    if(literal.find('%')!=literal.npos) throw std::invalid_argument("Hierarchical list placeholders are not supported");
}
}
const ListDefinition& find_list(const DocumentState& state,ObjectId id) {
    for(const auto& list:state.lists) if(list.id==id) return list;
    throw std::out_of_range("Missing list definition");
}
void detail::validate_numbering(const DocumentState& state) {
    std::unordered_set<ObjectId> ids;
    for(const auto& list:state.lists) {validate(list);if(!list.id || !ids.insert(list.id).second) throw std::invalid_argument("Duplicate/reserved list id");}
    for(const auto& p:state.paragraphs) if(p && p->list && !ids.contains(p->list)) throw std::invalid_argument("Paragraph references missing list");
}
ObjectId Edit::add_list(ListKind kind,std::uint32_t start,std::string pattern) {
    if(pattern.empty()) pattern=kind==ListKind::bullet ? "\xe2\x80\xa2" : "%1.";
    ListDefinition value{0,kind,start,std::move(pattern)};validate(value);
    value.id=allocate_id();draft_.lists.push_back(value);changed_=true;return value.id;
}
void Edit::set_paragraph_list(ParagraphId id,ObjectId list) {
    const auto at=index(id);if(list) (void)find_list(draft_,list);
    if(draft_.paragraphs[at]->list==list) return;
    auto p=std::make_shared<Paragraph>(*draft_.paragraphs[at]);p->list=list;draft_.paragraphs[at]=std::move(p);changed_=true;
}
// Only authored block order advances counters; registry IDs and pagination do not.
// Child table cells share their root story's counters, including interrupted lists.
std::vector<std::pair<ParagraphId,std::string>> list_labels(const DocumentState& state) {
    std::vector<std::pair<ParagraphId,std::string>> result;
    if(state.lists.empty()) return result;
    std::unordered_map<ObjectId,std::uint64_t> counters;
    std::function<void(StoryId)> visit=[&](StoryId owner) {
        for(const auto& block:find_story(state,owner).blocks) {
            if(block.kind==BlockKind::table) {
                const auto& table=find_table(state,block.id);
                for(const auto& cell:table_cell_extents(table)) visit(table_cell_at(table,cell.row,cell.column));
            } else {
                const auto& p=find_paragraph(state,block.id);if(!p.list) continue;
                const auto& list=find_list(state,p.list);
                auto [at,inserted]=counters.try_emplace(list.id,list.start);
                if(!inserted) ++at->second;
                auto label=list.pattern;
                if(list.kind==ListKind::decimal) label.replace(label.find("%1"),2,std::to_string(at->second));
                result.emplace_back(p.id,std::move(label));
            }
        }
    };
    visit(body_story);
    for(const auto& story:state.stories) if(story.kind!=StoryKind::body && story.kind!=StoryKind::table_cell) {counters.clear();visit(story.id);}
    return result;
}
}
