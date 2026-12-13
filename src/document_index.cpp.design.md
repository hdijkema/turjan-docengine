# Immutable publication indexes

A private DocumentIndex binds an exact DocumentState address to shared RegistryPositions. index_document verifies registry identities, positions and paragraph membership before reusing maps across text-only revisions. Topology changes rebuild the maps. The wrapper is rebound for publication, import/recovery and Undo/Redo, after validation and before observers. Readers never mutate it; copying a state preserves an old owner address and therefore cannot expose stale lookup after editing the copy. History shares unchanged maps rather than duplicating a large index per character. Tests must compare published lookup with copied/mutated states and structural Undo.

Published lookup also retains a weak control-block lifetime, not merely an address. A copied index cannot revive when an allocator reuses its former state address. The core contract recreates a different candidate at the exact same storage address to exercise this failure mode. Sealing takes the actual shared state owner.

## Immediate typing increment (SDK 0.41)

The trusted inline command rebinds the existing immutable registry-position maps directly to its new state/control block. Generic edits still verify topology before reuse. This optimization is unavailable to arbitrary host callbacks or copied foreign candidates.


## Immediate input refinement (SDK 0.41)

Paragraph block offsets are verified along with story ownership when history shares an index. Ordinary editor navigation resolves those offsets directly on sealed states; trusted inline drafts reuse unchanged maps throughout their private mutation.
