# docx_indexes.cpp design

Converts the outer TOC complex field into ContentsIndex plus an ordinary owned
bookmark range. Reader::begin_index begins the multi-paragraph cached result;
Reader::end_index publishes its stable index/range IDs. Inline PAGEREF fields inside
the result remain separate semantic source atoms. The original instruction is
inert data and ordinary result paragraphs retain their links and formatting.
Malformed nesting, secondary-story indexes and unclosed fields reject privately.

Writer::index_boundary emits standard begin/instruction/separate/end runs at the
range boundaries. Its internal bookmark is not redundantly exported as another
source bookmark. Existing source bookmark names remain the PAGEREF targets.
Index ranges reuse normal tracked bookmark transforms and atomic Undo. Removing an
owned range removes its index definition; partial edits can retain an empty result.

This module preserves index instructions and editable cached paragraphs. Generating
a new heading list or a complete Word index-options UI is separate work. Actual
page-reference values are computed by field_pagination, not by rewriting caches.


page_reference_target admits decimal PAGEREF targets plus hyperlink and MERGEFORMAT switches. Relative-page and custom formatting switches report unsupported input, rather than silently displaying the wrong decimal result.
