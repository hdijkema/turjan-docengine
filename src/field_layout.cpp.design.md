# field_layout.cpp design

Shapes a standalone scalar field's displayed value through the ordinary paragraph
line breaker, then maps every visual fragment back to the same canonical U+FFFC
source atom. This permits a date to wrap in a narrow cell without clipping or
inventing editable virtual offsets. Glyph runs remain generated; carets and cluster
boxes expose only the source atom's before/after positions on each fragment.

The immutable source/cache, history, field ID and cell metadata never change.
Only a paragraph containing exactly one scalar field uses this bounded path;
mixed text/field wrapping and numbered field-only paragraphs remain later work.
Normal font/style/line-spacing/cell-fit rules still use paragraph_lines, with no
second shaper or separate PDF implementation. Synthetic narrow-date tests check
multiple fragments, exact source geometry, history/recovery and save stability.
