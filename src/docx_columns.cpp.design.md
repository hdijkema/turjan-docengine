# docx_columns.cpp design

Private conversion of standard section cols metadata into PageSetup::columns.
read_columns admits equal widths, count 1..12, explicit inter-column gap and a
separator flag. It rejects malformed booleans/counts; validate_page rejects gaps
that leave no usable width. Explicit child widths and equalWidth=false report
unsupported input instead of silently turning into one column. No path I/O or
source XML handle escapes conversion. write_columns emits standard properties,
including inactive single-column gap/separator values; default metadata is omitted.

Reader::page and Reader::section share this converter. Model admission and actual
layout qualification remain distinct: rich objects, secondary stories and changing
section-column profiles are outside the first layout slice. Independent synthetic
ZIP/XML tests exercise standard three-save output and negative admission cases.
