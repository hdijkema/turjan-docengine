# column_layout.h design

Private synchronous interface to bounded column balancing and horizontal geometry
translation. ColumnBalance selects a physical zero-based page and positive body
height; the ordinary paginator owns all flow decisions. balanced_columns receives
an immutable source and a borrowed pass closure whose captured resources outlive
the call. It returns one owned LayoutResult or propagates errors/cancellation.
shift_column_line mutates only job-local retained geometry, never source text.
No host/widget dependency or persistent cache belongs to this interface.
