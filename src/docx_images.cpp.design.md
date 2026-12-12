# docx_images.cpp design

Own the bounded default-header and DrawingML-inline-picture mapping. Expanded XML names and part-local relationships identify header/image resources; malformed references reject before publication. PNG inspection precedes allocation, decoder budgets bound pixels/metadata, and JPEG signature recognition handles misnamed resources. Header text uses the same paragraph converter; image data becomes one managed atom with immutable pixels and accessibility metadata. Writer emits standard DrawingML, header section reference, local image edges and lossless PNG resources. Identity-equivalent 180-degree plus two flips normalizes without moving pixels; other rotations/crops/floating drawings and unsupported shape effects remain explicit loss reports. Source encoded JPEG bytes, ZIP names and sub-twip EMU remainders are not canonical. Pixel values after initial decoding survive subsequent saves. No file/network/GUI access is performed. Independent synthetic and hostile package tests, decoded pixel/history/layout tests and native host tests cover this path.


Import also caps aggregate decoded RGBA bytes (including repeated uses) at 64 MiB, independently of compressed OPC/PNG sizes. The unpublished Reader accumulates this budget; an over-budget picture rejects before graph publication. The independent header fixture uses a highly compressible large grayscale PNG referenced twice to qualify this bound.


## Memo compatibility increment (SDK 0.34, qualified Windows profile)

Header import/export handles distinct first/default story bindings and section titlePg. Every chosen header uses the ordinary scoped story/image/link conversion; no duplicated body text. Unsupported even headers remain explicit. Images in owned frame stories use the enclosing header part relationships.


## Book compatibility increment (Windows profile qualified)

Neutral noFill/no-outline properties do not become false loss reports. Paragraph-relative nonwrapping image anchors retain offsets, stacking and center rotation; inline image atoms remain separate. Each needed DrawingML namespace is emitted even when a text frame appeared earlier in the part.

The shared header/footer part reader/writer now belongs to docx_sections. This
module owns only image decoding, DrawingML picture conversion and scoped resources.


## Scientific document increment (SDK 0.38)

Picture admission distinguishes embedded pixels from an external r:link. The latter resolves only an External image relationship into inert metadata and emits an informational offline-placeholder notice. No network/filesystem fetch occurs. Empty identity srcRect is accepted, real cropping still rejects. Paragraph-relative wrapSquare/largest and physical distances roundtrip. write_images emits External relationships without manufacturing media parts. Linked pictures with an embedded cache, other wrap-side policies and unsupported effects reject explicitly.


## Large-document increment (SDK 0.40)

A generic application/octet-stream resource is admitted only after complete PNG/JPEG signature/decoder validation. Shared source parts decode once and count once against the aggregate 64 MiB image budget. Export groups placements by immutable pixel identity, writes one PNG and keeps each relationship/physical placement. Other MIME types and non-image data reject.
