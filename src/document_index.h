// SPDX-License-Identifier: LGPL-3.0-or-later
#pragma once
#include "turjan/document.h"
#include <unordered_map>
namespace turjan::detail {
struct RegistryPositions {
    std::unordered_map<ObjectId,std::size_t> paragraphs,stories,tables,objects,blocks;
    std::unordered_map<ParagraphId,StoryId> membership;
};
// Seal a validated private state at publication. Copies use linear lookup until
// sealed; readers never mutate indexes. Unchanged topology shares registry maps.
void index_document(const std::shared_ptr<DocumentState>&);
// Reuse proven unchanged registry positions after the controlled text primitive.
void index_text_document(const std::shared_ptr<DocumentState>&,const DocumentState&);
const RegistryPositions* document_index(const DocumentState&);
}
