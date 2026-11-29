# fields.h: read-only semantic field evaluation

This public core header defines FieldValue/FieldStatus and a caller-supplied
FieldLayout. It includes document.h for immutable content and stable IDs. It adds
no FLTK, renderer, runtime service or storage dependency. evaluate_field is pure
with respect to document/history and safe for immutable background snapshot input.

Supported initial kinds are bookmark_text (plain REF), bookmark_page (PAGEREF),
page (PAGE) and num_pages (NUMPAGES). Evaluation returns resolved text, needs_layout
or missing_target. Empty resolved text differs from an unresolved field. Bookmark
text is authored text only, with LF between structural paragraphs; styled copies,
nested field expansion and full Word field-code syntax are outside this profile.

FieldLayout carries a matching document revision, total physical page count, one
occurrence and bookmark page mappings. Physical pages are 1..count; displayed
numbers may restart or begin at zero and need not be <= total. Repeated header/
footer fields must be evaluated per occurrence. Caller still owns font/profile/
layout-result qualification; revision matching alone does not qualify geometry.

Unknown field IDs throw out_of_range. Invalid context throws invalid_argument;
stale revision throws RevisionConflict, including after undo restores identical
text. No context means needs_layout for page-dependent values. Missing bookmark
targets remain unresolved by ID even if another bookmark reuses the old name.
There is no computed cache stored in DocumentState and no automatic repagination.

Typelior's tests/model/bookmarks.cpp exercises the public API headlessly, including
synthetic page contexts. Those contexts test field projection, not real layout.
