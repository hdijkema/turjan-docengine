# Published registry lookup contract

RegistryPositions maps canonical IDs to stable vector positions and paragraph-to-story ownership. index_document seals a complete validated private state before publication. document_index returns a borrowed immutable map only for its exact published owner; copied drafts and independently edited candidates fall back to ordinary registry traversal. No file, GUI, thread-local or lazy mutable cache is involved.

## Immediate typing increment (SDK 0.41)

index_text_document is reserved for the controlled text primitive, whose operation cannot change registry identities, order or story membership. It retains exact-owner/control-block guards while sharing existing proven positions without a global scan.


## Immediate input refinement (SDK 0.41)

Registry positions also retain paragraph offsets within their owning story block sequence. Controlled text drafts share the proven topology maps before mutation; generic mutable candidates continue to use linear lookup until full publication.
