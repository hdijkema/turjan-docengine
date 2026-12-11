# field_pagination.h design

Private bookmark_page_values declaration shared only by the layout implementation.
The immutable result owns all borrowed snapshot/line data. The returned field-ID
map is an owned per-job value for the next pagination pass. Public SDK consumers
use layout_document; they cannot install a separate page-reference geometry model.
