# Export-local source positions

Writer::prepare_positions runs after note preparation and before any story is
written. It indexes original bookmark registry positions and endpoint paragraphs,
and groups objects by their anchor's first source paragraph. Generated ownership
bookmarks/index extents are suppressed through one set instead of repeated global
object scans. Original bookmark indices still own Word bookmark IDs and each
paragraph/object retains source order.

Writer::paragraph borrows these immutable groups for run boundaries, bookmark
endpoints, floating objects, notes, math and inline pictures. Recursive stories use
the same snapshot and globally unique source IDs; part-local relationship maps
remain separate. No input XML is cached and no source, history or file is changed.
Whole original/edited DOCX generations, bookmark/field/note fixtures and private
mixed-document inventories qualify semantic equivalence and export performance.
