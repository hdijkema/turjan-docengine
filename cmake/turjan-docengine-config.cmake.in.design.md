# Conditional installed engine package

Always import core with utf8proc/threads. Compute requested component closure
(renderer -> layout -> shaping), find only needed dependencies and import in order.
Reset FOUND flags per request; missing required components fail. Core imports no
HarfBuzz/FriBidi/UniBreak/Cairo/FreeType/FLTK dependency. Exports use namespace turjan.

## SDK 0.20 DOCX component

TURJAN_BUILD_DOCX defaults OFF. When enabled it builds turjan::docx from maintained conversion sources and privately vendored MIT miniz/pugixml sources. C is enabled only for this component. Core and renderer discovery remain independent; installed consumers request COMPONENTS docx explicitly. The archive exposes no private third-party headers, and their notices are installed. No build-time network request occurs. Typelior tests/docx verifies installed consumption without FLTK/font/Cairo discovery.
