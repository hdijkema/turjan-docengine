# Internal measured-row pagination contract

This private header is shared only by layout.cpp and table_pagination.cpp. It is
not installed and adds no third-party dependency. TableRow owns measured line,
cell and logical-row geometry. TableFragments owns copied output pieces and a
request to advance before the first piece. All source references are borrowed
from the caller's immutable snapshot for the duration of a call.

can_split_row checks a concrete bounded profile. row_start_height and split_row
share first-prefix constraints; an unsupported row reserves its entire band.
Invalid/failing/cancelled layout never changes the graph. See
[the complete flow contract](../docs/TABLE-ROW-CONTINUATIONS.md).
