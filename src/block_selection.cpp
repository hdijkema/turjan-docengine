// SPDX-License-Identifier: LGPL-3.0-or-later
#include "turjan/text_editor.h"
#include <algorithm>

namespace turjan {
namespace {
// Every endpoint has a path of paragraph/table blocks up through its owner
// stories. Their nearest common story gives one contiguous structural interval.
std::vector<std::pair<StoryId,std::size_t>> path(const DocumentState& state,Position at) {
    const auto boundaries=editing_boundaries(state,at.paragraph);
    if(!std::binary_search(boundaries.begin(),boundaries.end(),at.byte_offset)) throw std::invalid_argument("Selection splits a grapheme");
    std::vector<std::pair<StoryId,std::size_t>> result;
    StoryId owner=paragraph_story(state,at.paragraph); Block block{BlockKind::paragraph,at.paragraph};
    for(unsigned depth=0;depth<=16;++depth) {
        const auto& story=find_story(state,owner);
        const auto item=std::find(story.blocks.begin(),story.blocks.end(),block);
        if(item==story.blocks.end()) throw std::invalid_argument("Selection block has no owner");
        result.emplace_back(owner,static_cast<std::size_t>(item-story.blocks.begin()));
        if(story.kind!=StoryKind::table_cell) return result;
        block={BlockKind::table,story.owner}; bool found=false;
        for(const auto& parent:state.stories) if(std::find(parent.blocks.begin(),parent.blocks.end(),block)!=parent.blocks.end()) { owner=parent.id; found=true; break; }
        if(!found) throw std::invalid_argument("Selection table has no parent");
    }
    throw std::invalid_argument("Selection nesting exceeds 16 levels");
}
// Resolve current ownership after edits/history; preserve pointer direction in
// the stored anchors while projecting an ordered common-story interval.
BlockSelection span(const DocumentState& state,TextRange range) {
    const auto first=path(state,range.first.position),last=path(state,range.last.position);
    for(const auto& a:first) for(const auto& b:last) if(a.first==b.first) {
        if(a.second>b.second || (a.second==b.second && range.first.position.paragraph==range.last.position.paragraph && range.first.position.byte_offset>range.last.position.byte_offset))
            return {a.first,b.second,a.second,range.last.position,range.first.position};
        return {a.first,a.second,b.second,range.first.position,range.last.position};
    }
    throw std::invalid_argument("Selection endpoints have no common story");
}
ParagraphId edge_paragraph(const DocumentState& state,StoryId owner,bool last) {
    const auto& blocks=find_story(state,owner).blocks; const auto& block=last ? blocks.back() : blocks.front();
    if(block.kind==BlockKind::paragraph) return block.id;
    const auto& cells=find_table(state,block.id).cells;
    return edge_paragraph(state,last ? cells.back() : cells.front(),last);
}
}
// Ordinary paragraph/cell selections keep their established LiveRange. Only
// intervals crossing a table need independently tracked structural endpoints.
bool TextEditor::select_blocks(TextRange range) {
    const auto state=document_->snapshot(); const auto value=span(*state,range);
    const auto& blocks=find_story(*state,value.story).blocks;
    bool table=false;
    for(auto i=value.first;i<=value.last;++i) table|=blocks[i].kind==BlockKind::table;
    if(!table || (range.first.position.paragraph==range.last.position.paragraph && range.first.position.byte_offset==range.last.position.byte_offset)) return false;
    auto first=document_->track({range.first,range.first}),last=document_->track({range.last,range.last});
    selected_.reposition({range.last,range.last});
    blocks_.emplace(BlockAnchors{std::move(first),std::move(last),false,0});
    cells_.reset(); typing_style_.reset(); break_group(); return true;
}
// Whole main-story scope includes tables at either end without manufacturing
// empty source paragraphs. Its sentinel prevents reassociation after Open.
void TextEditor::select_document() {
    const auto state=document_->snapshot(); const auto& body=find_story(*state,body_story).blocks;
    if(std::none_of(body.begin(),body.end(),[](const auto& block) { return block.kind==BlockKind::table; })) {
        const auto a=body.front().id,b=body.back().id;
        select({{{a,0}},{{b,find_paragraph(*state,b).text.size()}}}); return;
    }
    const auto a=edge_paragraph(*state,body_story,false),b=edge_paragraph(*state,body_story,true);
    const Anchor first{{a,0}},last{{b,find_paragraph(*state,b).text.size()}};
    ParagraphId sentinel=0; for(const auto& block:body) if(block.kind==BlockKind::paragraph) { sentinel=block.id; break; }
    auto begin=document_->track({first,first}),end=document_->track({last,last});
    selected_.reposition({last,last});
    blocks_.emplace(BlockAnchors{std::move(begin),std::move(end),true,sentinel});
    cells_.reset(); typing_style_.reset(); break_group();
}
// Removed endpoints collapse through existing maps. A completed replacement
// clears this transient scope; whole-document scope also validates its sentinel.
std::optional<BlockSelection> TextEditor::block_selection() const {
    if(!blocks_) return {};
    const auto state=document_->snapshot(); const TextRange range{blocks_->first.value().first,blocks_->last.value().first};
    if(blocks_->entire) {
        const auto& body=find_story(*state,body_story).blocks;
        if(std::find(body.begin(),body.end(),Block{BlockKind::paragraph,blocks_->sentinel})==body.end()) return {};
        return BlockSelection{body_story,0,body.size()-1,range.first.position,range.last.position};
    }
    if(range.first.position.paragraph==range.last.position.paragraph && range.first.position.byte_offset==range.last.position.byte_offset) return {};
    return span(*state,range);
}
StoryId TextEditor::selection_story() const {
    if(const auto blocks=block_selection()) return blocks->story;
    return paragraph_story(*document_->snapshot(),selection().last.position.paragraph);
}
// Only direct boundary paragraphs are clipped; descendants of selected table
// blocks retain complete text, regardless of the initial cell hit offset.
std::pair<std::size_t,std::size_t> TextEditor::selected_interval(ParagraphId id) const {
    const auto state=document_->snapshot(); std::size_t begin=0,end=find_paragraph(*state,id).text.size();
    if(const auto blocks=block_selection()) {
        if(blocks->first_position.paragraph==id && paragraph_story(*state,id)==blocks->story) begin=blocks->first_position.byte_offset;
        if(blocks->last_position.paragraph==id && paragraph_story(*state,id)==blocks->story) end=blocks->last_position.byte_offset;
    }
    return {begin,end};
}
// Remove only selected owned structure and text. Existing source primitives
// retain outside prefixes/suffixes and restore the complete graph in one Undo.
Position TextEditor::replace_blocks(Edit& edit) {
    const auto range=*block_selection(); const auto state=document_->snapshot();
    const auto source=find_story(*state,range.story).blocks;
    std::vector<ParagraphId> paragraphs; std::vector<ObjectId> objects,fields;
    for(auto i=range.first;i<=range.last;++i) if(source[i].kind==BlockKind::paragraph) paragraphs.push_back(source[i].id);
    auto selected=[&](Position at) {
        if(std::find(paragraphs.begin(),paragraphs.end(),at.paragraph)==paragraphs.end()) return false;
        const auto [begin,end]=selected_interval(at.paragraph);
        return at.byte_offset>=begin && (at.byte_offset<end || (blocks_->entire && at.byte_offset==end));
    };
    // Managed references are removed by source erase below; pre-removing their
    // slots would shift the snapshot's saved boundary offsets a second time.
    for(const auto& object:state->objects) for(const auto& bookmark:state->bookmarks)
        if(!object.inline_reference && bookmark.id==object.anchor && selected(bookmark.range.first.position)) objects.push_back(object.id);
    for(const auto& field:state->fields) if(!field.inline_value && selected(field.at.position)) fields.push_back(field.id);
    for(const auto& index:state->indexes) {
        const auto extent=std::find_if(state->bookmarks.begin(),state->bookmarks.end(),[&](const auto& b) {return b.id==index.extent;});
        if(selected(extent->range.first.position) && selected(extent->range.last.position)) edit.remove_bookmark(index.extent);
    }
    for(auto id:objects) edit.remove_anchored_object(id);
    for(auto id:fields) edit.remove_field(id);
    // A table-only interval needs a replacement paragraph at its actual boundary.
    if(paragraphs.empty()) paragraphs.push_back(edit.insert_paragraph(range.story,range.first,""));
    for(auto i=range.first;i<=range.last;++i) if(source[i].kind==BlockKind::table) edit.remove_table(source[i].id);
    const auto first=paragraphs.front(); std::size_t offset=0;
    for(auto id:paragraphs) {
        std::size_t begin=0,end=0;
        if(std::any_of(state->paragraphs.begin(),state->paragraphs.end(),[&](const auto& p) { return p->id==id; })) {
            const auto interval=selected_interval(id); begin=interval.first; end=interval.second;
        }
        if(id==first) offset=begin;
        edit.erase(id,begin,end);
        if(id!=first) edit.join_paragraphs(first,id);
    }
    return {first,offset};
}
} // namespace turjan
