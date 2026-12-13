# Private floating-frame placement contract

frame_origin consumes immutable geometry, page setup and an optional paragraph top,
returning physical coordinates for page, margin or paragraph anchoring. It performs
no file/GUI work. margin_frame_pages scans retained body source occurrences and
returns object-ID to zero-based page assignments; unsupported nonbody or missing
anchors throw. These are job-local values, not canonical authored page numbers.

layout.cpp seeds the next pagination trial with those assignments; page_stories.cpp
uses the same origin calculation for final ink, clips and pointer geometry. Eight
immutable trials bound convergence alongside page fields. Synthetic and private
read-only tests cover exclusions before anchor paragraphs and exact save stability.

The derived FramePages map now also includes fitting floating table IDs. Those IDs share the globally unique source namespace with anchored frames; no page index or new bookmark is persisted in the table model. Resolution remains owner-thread-independent, immutable layout work.
