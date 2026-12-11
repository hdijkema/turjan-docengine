# docx_controls.cpp design

Private DOCX conversion for locally owned scalar and table-cell content controls.
read_control maps text/date/dropdown type, alias, tag, Word metadata ID and choice
library to ContentControl. Unsupported types/properties remain explicit coverage
issues. Input strings are inert UTF-8 data; no XPath, macro or network evaluation
is performed. read_control reports external dataBinding detachment as information:
the declared import profile is a self-contained local control, not a document-
management or SharePoint connection. The cache remains the visible local value.

Scalar controls use ordinary atomic Field slots; date values reuse DateControl.
Whole-cell controls wrap the existing cell Story and retain its full block content.
row_cells traverses exactly these declared wrappers, so a wrapped tc is counted
once in grid coverage instead of being mistaken for a missing cell. Real sparse
grids still fail. write_control emits standard self-contained SDT properties and
returns the content node; existing paragraph/cell writers own formatted contents.

No parallel text model, GUI or path I/O belongs here. Qualification uses synthetic
packages and the read-only private report, with repeated saves, source preservation,
strict malformed/type rejection and model/host recovery checks.


## Qualified structured-report compatibility

External bindings are explicitly detached when normalizing to the declared local-control profile. Visible values, type, choices and local metadata remain editable; this does not implement document-management service synchronization.
