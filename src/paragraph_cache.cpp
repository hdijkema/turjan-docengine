// SPDX-License-Identifier: LGPL-3.0-or-later
#include "paragraph_cache.h"
#include "note_layout.h"
#include "page_stories.h"
namespace turjan::detail {
namespace {
constexpr std::size_t budget=128*1024*1024;
// Count owned allocations conservatively; font/pixel resources remain shared.
std::size_t storage(const std::vector<LineBox>& lines,std::span<const LayoutIssue> issues) {
    std::size_t bytes=sizeof(ParagraphCache)+lines.capacity()*sizeof(LineBox)+issues.size()*sizeof(LayoutIssue);
    for(const auto& line:lines) {
        bytes+=line.carets.capacity()*sizeof(CaretStop)+line.clusters.capacity()*sizeof(ClusterBox)+line.runs.capacity()*sizeof(PlacedRun)+line.images.capacity()*sizeof(InlineImage)+line.rules.capacity()*sizeof(InlineRule);
        for(const auto& run:line.runs) {
            bytes+=run.shaped.text.capacity()+run.shaped.glyphs.capacity()*sizeof(ShapedGlyph)+run.shaped.graphemes.capacity()*sizeof(std::size_t)+run.shaped.missing_clusters.capacity()*sizeof(std::size_t);
            for(const auto& glyph:run.shaped.glyphs) bytes+=glyph.ligature_carets.capacity()*sizeof(double);
        }
    }
    return bytes;
}
}
void ParagraphCache::clear() {entries_.clear();content_.clear();owners_.clear();bytes_=0;hits=misses=0;}
// Rebind only a private preflight copy. Live worker entries retain their strict
// allocation retirement, including the identity lifetime of derived paint data.
void ParagraphCache::admit_detached(Snapshot source) {
    if(!source) return;
    for(const auto& p:source->paragraphs) {
        const auto at=entries_.find(p->id);if(at==entries_.end()) continue;
        const auto& before=*at->second.owner;
        if(before.text==p->text && before.style==p->style && before.characters==p->characters) at->second.owner=p;
    }
}
// Retire changed source even after cancellation; retain no historical graph.
void ParagraphCache::begin(Snapshot source) {
    hits=misses=0;owners_.clear();
    for(const auto& p:source->paragraphs) owners_.emplace(p->id,p);
    for(auto at=entries_.begin();at!=entries_.end();) {
        const auto owner=owners_.find(at->first);
        if(owner==owners_.end() || owner->second!=at->second.owner) {bytes_-=at->second.bytes;at=entries_.erase(at);}
        else ++at;
    }
    content_.clear();for(const auto& [id,entry]:entries_) content_.emplace(std::hash<std::string>{}(entry.owner->text),id);
}
// Generated/field/object inputs can change without changing a paragraph owner.
bool ParagraphCache::eligible(const Paragraph& p,const NoteFlow* notes,const ParagraphWrap* wrap) const {
    const auto owner=owners_.find(p.id);
    if(owner==owners_.end() || owner->second.get()!=&p || p.list) return false;
    if(wrap && (wrap->first_byte || !wrap->exclusions.empty())) return false;
    return !notes || (!notes->references.contains(p.id) && !notes->prefixes.contains(p.id) && !notes->pictures.contains(p.id) && !notes->fields.contains(p.id));
}
// Hashes only narrow candidates. Exact source/style/context comparison admits
// cross-paragraph reuse; returned line/issue identities are rebound to this owner.
std::optional<std::vector<LineBox>> ParagraphCache::reuse(const Paragraph& p,double origin,double width,const CellOptions* cell,const NoteFlow* notes,const ParagraphWrap* wrap,std::vector<LayoutIssue>& issues) const {
    if(eligible(p,notes,wrap)) {
        const auto candidates=content_.equal_range(std::hash<std::string>{}(p.text));
        for(auto candidate=candidates.first;candidate!=candidates.second;++candidate) {
            const auto& entry=entries_.at(candidate->second);
            if(entry.origin!=origin || entry.width!=width || entry.cell!=(cell ? std::optional{*cell} : std::nullopt) || entry.owner->text!=p.text || entry.owner->style!=p.style || entry.owner->characters!=p.characters) continue;
            for(auto issue:entry.issues) {issue.at.paragraph=p.id;issues.push_back(issue);}
            std::vector<LineBox> lines=entry.lines;for(auto& line:lines) line.paragraph=p.id;return lines;
        }
    }
    return {};
}
// Mutable worker counters remain private. Frozen readers never change them.
std::optional<std::vector<LineBox>> ParagraphCache::get(const Paragraph& p,double origin,double width,const CellOptions* cell,const NoteFlow* notes,const ParagraphWrap* wrap,std::vector<LayoutIssue>& issues) {
    if(auto lines=reuse(p,origin,width,cell,notes,wrap,issues)) {++hits;return lines;}
    ++misses;return {};
}
std::shared_ptr<const ParagraphCache> ParagraphCache::freeze() const {return std::make_shared<const ParagraphCache>(*this);}
// Retain a stable bounded working set instead of thrashing on large scans.
void ParagraphCache::put(const Paragraph& p,double origin,double width,const CellOptions* cell,const NoteFlow* notes,const ParagraphWrap* wrap,const std::vector<LineBox>& lines,std::span<const LayoutIssue> issues) {
    if(!eligible(p,notes,wrap)) return;
    if(auto at=entries_.find(p.id);at!=entries_.end()) {
        const auto candidates=content_.equal_range(std::hash<std::string>{}(at->second.owner->text));
        for(auto candidate=candidates.first;candidate!=candidates.second;) {if(candidate->second==p.id) candidate=content_.erase(candidate);else ++candidate;}
        bytes_-=at->second.bytes;entries_.erase(at);
    }
    const auto bytes=storage(lines,issues);if(bytes>budget-bytes_) return;
    entries_.emplace(p.id,Entry{owners_.at(p.id),origin,width,cell ? std::optional{*cell} : std::nullopt,lines,{issues.begin(),issues.end()},bytes});bytes_+=bytes;
    content_.emplace(std::hash<std::string>{}(p.text),p.id);
}
}
