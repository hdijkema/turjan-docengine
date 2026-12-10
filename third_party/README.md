# Private DOCX dependencies

The optional DOCX archive includes small independently buildable open-source libraries. Their source
is vendored so ordinary configuration/building requires no network access.
`UPSTREAM.json` in each directory records the exact tag, commit, file sizes and
SHA-256 digests. Source and copyright/license notices remain unchanged.

| Component | Pinned version | Responsibility | License |
|---|---|---|---|
| [pugixml](https://github.com/zeux/pugixml) | 1.15, `ee86beb30e4973f5feffe3ce63bfa4fbadf72f38` | XML DOM/parser/serialization | MIT, `pugixml/LICENSE.md` |
| [miniz](https://github.com/richgel999/miniz) | 3.0.2, `293d4db1b7d0ffee9756d035b9ac6f7431ef8492` | In-memory ZIP compression/decompression/CRC | MIT, `miniz/LICENSE` |

This Make or Reuse Open Source decision avoids implementing ZIP/XML and avoids
large office frameworks or paid functionality. Neither library supplies document
semantics; the engine's compact mappings remain ours to maintain. Both are
self-contained and can be built/maintained independently. They are private
implementation details with no headers exposed through the public SDK. MIT
notices are installed with the optional component. No fork was necessary.

`miniz_export.h` is a local static-build shim: upstream normally generates it
through its own CMake. `MINIZ_NO_STDIO`, `MINIZ_NO_TIME` and
`MINIZ_NO_ZLIB_COMPATIBLE_NAMES` keep its private build memory-based and avoid
generic zlib aliases. Updating a dependency requires checking its license,
updating the pinned manifest, building installed consumers and rerunning hostile
package/roundtrip tests. Public SDK source keeps its existing LGPL grant.

## Inline image codecs (SDK 0.33)

- [LodePNG](https://github.com/lvandeve/lodepng), commit `95678a980e3f3d5633fa4a58a8d3e7b3854d64ee`, zlib license: bounded PNG decode and lossless PNG encode. No external dependencies or disk access.
- [stb_image](https://github.com/nothings/stb), commit `6b5799bae8a1fe3792691ef4b72ae26434c3e799`, MIT selected from MIT/Unlicense: in-memory JPEG decode only. No stdio, HDR, network, OS codec or public SDK type. The header's original notices remain intact; LICENSE contains its MIT alternative.

Each manifest pins original source hashes. Existing core remains free of image codecs; they are compiled only in optional DOCX. Reader recognizes JPEG bytes despite a PNG resource name and reports this normalization. All admitted pictures export to lossless PNG from canonical decoded pixels. Large imaging frameworks, platform codecs and new binary SDK dependencies were unnecessary. See writer ADR 109 and the header/image source designs for bounds, tradeoffs and qualification.
