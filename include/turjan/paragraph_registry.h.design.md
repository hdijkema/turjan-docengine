# Paragraph reference blocks

ParagraphRegistry is the canonical ordered reference registry inside DocumentState.
Story blocks still own authored traversal order. Paragraph objects remain immutable
and shared; this class only stores their owning shared_ptr values.

The root is a standard vector of shared 256-element arrays. Copying a revision
copies about N/256 block references, not N paragraph references. Const indexing
and random-access iteration return the existing references. Mutable indexing or
iterator dereference clones the affected array when shared. A controlled text edit
therefore replaces one reference in one block. There is no global pool, allocator,
mutable cross-thread cache or additional document authority.

Structural insertion, range erase and predicate erase build a new root privately
and swap after success. Their cost remains linear; they do not occur in the fixed
inline typing command. push_back isolates a partial shared tail, reserve reserves
root capacity, and move leaves the source empty. Allocation failure preserves the
previous logical value. Equality compares paragraph pointers like the former
vector while skipping identical block storage.

Iterators are random access, not contiguous: no data()/span interface or mutable
std::vector conversion is offered. Indices must be in bounds; at checks them.
Iterators borrow their registry owner, which must remain alive.
Iterator subtraction/ordering requires the same owner. Structural mutations
invalidate iterators. Borrowed mutable references must not survive mutation or a
subsequent value copy. Read immutable snapshots through const access. Foreign
checkpoint admission still detaches reference blocks and clones paragraph values,
protecting against mutable aliases borrowed before admission.

The installed public header uses ordinary C++20 containers/ownership. Static
consumers rebuild for SDK 0.41. Serialization visits the same paragraph sequence
and fields; no checkpoint or DOCX representation changes. Core tests cover four
block boundaries, shared untouched blocks, cross-block insert/erase/reverse, move
and borrowed foreign aliases. Integration suites retain graph/history/source and
independent layout/paint qualification.
