# Source module map

| Module | Responsibility |
| --- | --- |
| [document.h](../include/turjan/document.h), [implementation](../src/document.cpp) | Immutable state, atomic commands, tracked ranges, grouped history and validated checkpoint import |
| [style.h](../include/turjan/style.h), [implementation](../src/style.cpp) | Resolved paragraph styles and authored twips/page validation |
| [structure.h](../include/turjan/structure.h), [validation](../src/structure.cpp), [edits](../src/structure_edit.cpp) | Canonical stories/tables/frames/notes and atomic ownership/deletion |
| [fields.h](../include/turjan/fields.h), [implementation](../src/fields.cpp) | Bookmark references and revision-bound semantic field evaluation |
| [text_editor.h](../include/turjan/text_editor.h), [implementation](../src/text_editor.cpp) | Headless body commands with independent tracked selection |
| [shaping.h](../include/turjan/shaping.h), [implementation](../src/shaping.cpp) | Exact font ownership and worker-local directed run shaping |
| [layout.h](../include/turjan/layout.h), [implementation](../src/layout.cpp) | Bidi/fallback, line/page flow, glyph/caret/hit geometry |
| [layout_session.h](../include/turjan/layout_session.h), [implementation](../src/layout_session.cpp) | Coalesced background current-revision layout and joined lifetime |
| [render.h](../include/turjan/render.h), [implementation](../src/render.cpp) | Canonical clipped RGB, measured glyph ink and embedded-font PDF |
| [CMakeLists.txt](../CMakeLists.txt), [config](../cmake/turjan-docengine-config.cmake.in) | Independent build, separate exports and conditional package discovery |
| [document contracts](../tests/document.cpp), [installed consumer](../tests/consumer/main.cpp) | Core behavior and source-independent package contracts |

Each listed maintained file has its own adjacent `<filename>.design.md` for public
contracts or internal chains/lifetimes/failures. [Architecture](ARCHITECTURE.md)
connects these modules to the widget/application, and [API](../API.md) explains use.

## Per-source contracts

- Document: [API](../include/turjan/document.h.design.md), [internals](../src/document.cpp.design.md).
- Styles: [API](../include/turjan/style.h.design.md), [internals](../src/style.cpp.design.md).
- Topology: [API](../include/turjan/structure.h.design.md), [validation](../src/structure.cpp.design.md), [edits](../src/structure_edit.cpp.design.md).
- Fields: [API](../include/turjan/fields.h.design.md), [internals](../src/fields.cpp.design.md).
- Text commands: [API](../include/turjan/text_editor.h.design.md), [internals](../src/text_editor.cpp.design.md).
- Shaping: [API](../include/turjan/shaping.h.design.md), [internals](../src/shaping.cpp.design.md).
- Layout: [API](../include/turjan/layout.h.design.md), [internals](../src/layout.cpp.design.md).
- Worker: [API](../include/turjan/layout_session.h.design.md), [internals](../src/layout_session.cpp.design.md).
- Rendering: [API](../include/turjan/render.h.design.md), [internals](../src/render.cpp.design.md).
- Packaging: [build](../CMakeLists.txt.design.md), [config](../cmake/turjan-docengine-config.cmake.in.design.md).

The initial table path is TextEditor::insert_table -> canonical structure_edit ->
layout.cpp paragraph_lines/row placement -> LayoutPage::cells -> render.cpp clip/grid.
Text commands remain story-local. [Profile and limits](LAYOUT.md#equal-column-table-profile).

ImageData in structure.h/structure.cpp owns bounded decoded RGBA bytes;
structure_edit.cpp attaches them through Edit::add_image and document.cpp isolates
checkpoint imports. This foundation is independent of the later image layout/input
adapter. It introduces no core image-codec or storage dependency.
