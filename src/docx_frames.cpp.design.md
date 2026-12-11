# Editable page-relative DOCX text frames

`Reader::text_frame` recognizes a DrawingML `wps:wsp` in `wp:anchor` by expanded namespace. Supported placement is page-relative, horizontal, nonwrapping, top-aligned, zero padding, rectangular and without fill/outline/rotation. Unsupported geometry is diagnosed rather than silently projected into body text.

The reader creates an exclusive collapsed bookmark, a text-box object and its owned story. Pending XML nodes borrow the current OPC part document only until `read_frames` runs after the anchor paragraph has been published. Recursive story conversion uses ordinary paragraph, image and field readers. Stable IDs are copied before registry growth.

The writer emits DrawingML from canonical geometry and editable owned paragraphs. It emits no VML duplicate, opaque source XML or cached page image. Images/links use the enclosing header's relationship scope. Header binding controls whether the frame repeats on all pages or only the first page. Layout admits this first profile only for bound header anchors; body wrapping and linked-frame continuation remain separate work.

Verification: synthetic `typelior/tests/docx/review.py`, recovery/native layout tests and private read-only DOCX/PDF comparison. Exact clipping and page-frame hit testing use shared retained line geometry.


## Book compatibility increment (Windows profile qualified)

Modern and legacy rectangular frames share one canonical model. VML physical units normalize to twips; internal padding, wide wrap distances, fill/outline and z order survive standard DrawingML export. Unknown shapes/placement/direction/effects remain reported. The parser retains no opaque VML gfxdata.
