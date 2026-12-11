# docx_table_styles.cpp design

Selects borrowed XML formatting layers for a concrete table cell, with inherited
whole-table defaults followed by bands, columns, rows and corners. Row/column band
sizes, table-look flags, leading header rows and cell extents determine conditions.
Zero band size disables that band; negative values reject. The ordinary table
reader materializes font, shading, margins, vertical alignment and shared borders;
direct source cell/run properties win afterward. Applied unsupported conditional
properties remain coverage issues. Original style links are normalized explicitly
to direct editable appearance, rather than advertising live conditional styles.

Office precedence and corner gating follow Microsoft's documented deviations:
[table styles](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-oi29500/14452bbe-be4d-4dbb-90e6-3d23ae9361bc)
and [conditional formatting](https://learn.microsoft.com/en-us/openspecs/office_standards/ms-oi29500/2ac331d4-cf1e-4fa0-8bca-6da74411e284).
Toggle values in table layers are absolute. Existing pugixml/property converters
are reused; no office framework or second style/rendering system is introduced.

table_condition validates source cnfStyle caches and reports their normalization
to table-look/position-derived formatting. Arbitrary manual condition masks are
not a retained second authority. New synthetic tests cover first-row white/bold
text, body banding and a direct fill overriding a conditional fill. This is bounded
appearance materialization, not full Word table-style editing/continuation parity.
