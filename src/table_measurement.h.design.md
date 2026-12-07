# table_measurement.h

Private shared measurement rule used by native layout and DOCX export. No new
public value, ABI, persistence format or external dependency is introduced.
`detail::table_width_budget(table, parent_width)` takes the containing text
extent in twips. Modern relative widths multiply that full extent by the
hundredths-of-percent value. Left indentation moves the table; it never shrinks
the percentage basis. Physical/automatic fitting reserves the effective left
indent. Cell margins stay inside cells, never in the percentage basis.

Callers own preferred-column proportions, structural minima, integral OOXML
rounding and placement. This function does not implement legacy Word 2007/2010
measurement, outer-border corrections or text-dependent autofit. It is stateless
and noexcept; callers already validate tables and parent geometry.

Typelior tests/layout/percent_widths.cpp exercises the shared rule through layout,
PDF, actual DOCX and reimport, including nested tables, parent resize and Undo.
The retained Word comparison records the remaining border-width/origin deltas.
