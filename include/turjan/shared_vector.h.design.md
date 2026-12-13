# SharedVector value storage

A compact adapter over the existing C++ standard vector and shared ownership.
Immutable document registries and individual page payloads share backing storage
between revisions. Mutable access detaches the complete owning vector before
returning a reference or iterator. This is vector-level copy-on-write, not a
persistent tree or an alternative text buffer. Paragraph text still uses UTF-8
strings and immutable paragraph ownership.

The API retains vector iteration, access, insertion/erasure and explicit write()
for generic vector-only algorithms. Iterator offsets are captured before detach.
Null storage represents an empty vector without one allocation per empty page
payload. shares_storage() is an identity test for known unchanged data, not a
semantic comparison. Equality still compares values when storage differs.

Copy/read may occur concurrently on separately owned immutable values. Mutation
requires exclusive access to that value; no mutable reference/iterator may
survive another value copy or mutation. This borrowed-reference restriction is
explicit because raw vector references cannot trigger a later detachment.
Foreign document admission therefore forces registry isolation before publication.
The existing owner-thread document and renderer contracts remain in force.

Existing standard-vector algorithms are reused; topology edits may deliberately
request write(). The typing path should not detach unmodified stories/tables.
Qualification must cover copied-value isolation, foreign borrowed aliases,
exception/rollback paths, history, installed ABI consumers and page payload reuse.
