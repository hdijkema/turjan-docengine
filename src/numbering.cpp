// SPDX-License-Identifier: LGPL-3.0-or-later
#include "numbering_internal.h"
#include <algorithm>
#include <array>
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
    if(list.marker) {ParagraphStyle style;style.character=*list.marker;validate_style(style);(void)grapheme_boundaries(style.character.family);}
    if(list.level>8 || (!list.root && list.level)) throw std::invalid_argument("Invalid list level/family");
    auto literal=list.pattern;bool placeholder=false;
    for(std::size_t n=0;n<literal.size();) {
        if(literal[n]!='%') {++n;continue;}
        if(list.kind!=ListKind::decimal || n+1>=literal.size() || literal[n+1]<'1' || literal[n+1]>'1'+list.level)
            throw std::invalid_argument("Invalid list level placeholder");
        if(!list.root && (literal[n+1]!='1' || placeholder)) throw std::invalid_argument("Independent list needs one placeholder");
        placeholder=true;literal.erase(n,2);
    }
    if(list.kind==ListKind::decimal && !placeholder) throw std::invalid_argument("Decimal list needs a placeholder");
}
}
const ListDefinition& find_list(const DocumentState& state,ObjectId id) {
    for(const auto& list:state.lists) if(list.id==id) return list;
    throw std::out_of_range("Missing list definition");
}
void detail::validate_numbering(const DocumentState& state) {
    std::unordered_set<ObjectId> ids;
    for(const auto& list:state.lists) {validate(list);if(!list.id || !ids.insert(list.id).second) throw std::invalid_argument("Duplicate/reserved list id");}
    for(const auto& list:state.lists) if(list.root) {
        const auto& root=find_list(state,list.root);
        if(root.level || root.root!=root.id) throw std::invalid_argument("Invalid list family root: list="+std::to_string(list.id)+" root="+std::to_string(list.root)+" root.level="+std::to_string(root.level)+" root.root="+std::to_string(root.root));
        if(std::count_if(state.lists.begin(),state.lists.end(),[&](const auto& other) {return other.root==list.root && other.level==list.level;})!=1) throw std::invalid_argument("Duplicate list family level");
    }
    for(const auto& style:state.styles) if(style.list && *style.list && !ids.contains(*style.list)) throw std::invalid_argument("Style references missing list");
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
    struct Counter {std::array<std::uint64_t,9> values{};std::array<bool,9> used{};};
    std::unordered_map<ObjectId,Counter> counters;
    std::function<void(StoryId)> visit=[&](StoryId owner) {
        for(const auto& block:find_story(state,owner).blocks) {
            if(block.kind==BlockKind::table) {
                const auto& table=find_table(state,block.id);
                for(const auto& cell:table_cell_extents(table)) visit(table_cell_at(table,cell.row,cell.column));
            } else {
                const auto& p=find_paragraph(state,block.id);if(!p.list) continue;
                const auto& list=find_list(state,p.list);
                auto& counter=counters[list.root ? list.root : list.id];
                const auto level=list.level;
                if(counter.used[level]) ++counter.values[level];else {counter.values[level]=list.start;counter.used[level]=true;}
                for(std::size_t n=level+1;n<9;++n) counter.used[n]=false;
                auto label=list.pattern;
                if(list.kind==ListKind::decimal) for(std::size_t n=0;n<label.size();) {
                    if(label[n]!='%') {++n;continue;}
                    const auto part=static_cast<std::size_t>(label[n+1]-'1');std::uint64_t value=1;
                    if(counter.used[part]) value=counter.values[part];
                    else for(const auto& definition:state.lists) if(definition.root==list.root && definition.level==part) {value=definition.start;break;}
                    const auto text=std::to_string(value);label.replace(n,2,text);n+=text.size();
                }
                result.emplace_back(p.id,std::move(label));
            }
        }
    };
    visit(body_story);
    for(const auto& story:state.stories) if(story.kind!=StoryKind::body && story.kind!=StoryKind::table_cell) {counters.clear();visit(story.id);}
    return result;
}
}
