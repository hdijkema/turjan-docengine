# Document contract tests

Tests use explicit exceptions instead of assert, so Release builds check behavior.
unicode_and_atomicity distinguishes LF from paragraph boundaries, preserves bytes,
rejects invalid UTF-8/positions and verifies rollback leaves state/history intact.
sharing_and_history checks immutable allocation sharing, split/join identities,
monotonic undo revisions, bounded history, branching and never-reused IDs.

notifications tests real post-commit visibility, cancelling a pending recipient,
reentrant command rejection and destruction of subscriptions. asynchronous_proposals
ensures a stale AI action never executes, even after undo, and an accepted compound
proposal has one undo step. snapshot_threads reads published states on a worker and
rejects commands there. This is not a race detector or proof of arbitrary concurrent
writes: the supported contract is single-owner mutation plus immutable readers.

All content is synthetic. There is no filesystem, GUI, Word installation, AI model,
patient data or network requirement. Failures produce a nonzero process exit.

Phase 2 tests cover extended grapheme clusters (combining accents, emoji modifiers,
ZWJ and regional-indicator pairs), insertion affinity, deletion collapse/exact undo,
compound split/join maps, late range registration and undoing appended paragraphs.
They also reject cross-thread range reads/reentrant registration, and verify frozen
ranges after Document destruction. Formatting tests cover physical page validation,
ordered tabs, provenance copied on split, equal-value no-ops and atomic undo/redo.

Unicode qualification update: utf8proc 2.12.0/data 18.0.0 is required by the package
and exposed read-only through unicode_version(). Runtime data version and existing
grapheme cases are checked without changing authored UTF-8 or coordinate semantics.
See ADR-025 for upstream conformance and installed-consumer evidence.

## Paragraph pagination (2026-12-03)

Style snapshot/split/no-op/history tests include all pagination flags to ensure complete style preservation.

Replacement notification tests distinguish successful replacement/Undo/Redo from ordinary adjacent edits and invalid proposals. A grouped replacement plus an ordinary append must keep the replacement flag on group Undo/Redo.

Registry-index controls reverse a copied paragraph registry, import it, then join/undo paragraphs. Lookup must remain correct on the mutable copy, republished snapshot and retained original. This detects accidental use of another state owner's index.

Published lookup also retains a weak control-block lifetime, not merely an address. A copied index cannot revive when an allocator reuses its former state address. The core contract recreates a different candidate at the exact same storage address to exercise this failure mode. Sealing takes the actual shared state owner.


## Immediate input refinement (SDK 0.41)

SDK 0.41 controls cover copy-on-write iterator mutations, foreign checkpoint admission with an existing mutable borrowed registry alias, grapheme-aware peer selection normalization inside notification, inline change attribution, full graph validity, atomic invalid input and Undo/Redo source restoration.


SDK 0.41 installs ParagraphRegistry with shared reference blocks. Structural
predicate deletion uses its private-rebuild erase_if operation rather than a
contiguous std::vector overload; unchanged paragraph objects remain shared. Core
controls cover block-boundary edits, immutable copies, iterators and foreign aliases.


Contents-index extents can become reversed or overlap when endpoint affinities
transform during text insertion. The fixed inline command uses complete graph
validation/general invalidation whenever indexes exist. A collapsed extent with
opposite endpoint affinities rejects insertion atomically; the regression was
observed failing before this guard and passing after it. This does not relax
metadata validation to achieve the ordinary-body latency target.
