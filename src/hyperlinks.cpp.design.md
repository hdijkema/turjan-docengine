# Semantic hyperlink ranges

Paragraph owns sorted nonoverlapping half-open UTF-8 ranges and target/tooltip
strings. hyperlink_at is a borrowed lookup, excluding the end boundary; invalid
outside offsets throw. Targets are opaque data (including #bookmark), bounded to
32768 bytes, valid UTF-8 without controls; no URI is opened by this module.

validate_hyperlink_spans rejects malformed imported/recovered state. append merges
only adjacent equal targets/tooltips; projections never erase linked text or alter
character appearance. Edit::set_hyperlink retains prefix/suffix metadata, replaces
the requested interval, validates a COW paragraph and sets changed only when values
differ. Empty target removes metadata; an empty range is a no-op. Text primitives
install projected vectors with their text/character data in one atomic history
entry. Stable paragraph IDs provide identity; span segmentation is canonical
value data, like character runs. Native/host policy is outside the core.

Synthetic model tests cover UTF-8, half-open hits, typing at/inside boundaries,
case conversion, partial/full deletion, split/join, no-op/rollback, Undo and
checkpoint validation. This is not a general OLE/rich-content/link-preview system.
