# Published registry lookup contract

RegistryPositions maps canonical IDs to stable vector positions and paragraph-to-story ownership. index_document seals a complete validated private state before publication. document_index returns a borrowed immutable map only for its exact published owner; copied drafts and independently edited candidates fall back to ordinary registry traversal. No file, GUI, thread-local or lazy mutable cache is involved.
