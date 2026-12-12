// SPDX-License-Identifier: LGPL-3.0-or-later
#include "docx_internal.h"
namespace turjan::docx {
// Build part-independent source indexes once per immutable export. Original
// bookmark indices still own Word IDs; paragraph/object order is never changed.
void Writer::prepare_positions() {
    for(std::size_t n=0;n<state->bookmarks.size();++n) {
        const auto& bookmark=state->bookmarks[n];bookmark_positions.emplace(bookmark.id,n);
        const auto first=bookmark.range.first.position.paragraph,last=bookmark.range.last.position.paragraph;
        paragraph_bookmarks[first].push_back(n);if(first!=last) paragraph_bookmarks[last].push_back(n);
    }
    generated_anchors=note_anchors;
    for(const auto& index:state->indexes) generated_anchors.insert(index.extent);
    for(const auto& object:state->objects) {
        const auto& anchor=state->bookmarks.at(bookmark_positions.at(object.anchor));
        paragraph_objects[anchor.range.first.position.paragraph].push_back(&object);
        if(object.inline_reference || object.kind==AnchoredKind::text_box ||
           (object.kind==AnchoredKind::image && (object.image || !object.external_image.empty()) && anchor.name.starts_with("_Turjan"))) generated_anchors.insert(object.anchor);
    }
}
}
