# Private DOCX dependencies

The optional DOCX archive includes two small MIT-licensed libraries. Their source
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
