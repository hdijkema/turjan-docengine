# Conditional installed engine package

Always import core with utf8proc/threads. Compute requested component closure
(renderer -> layout -> shaping), find only needed dependencies and import in order.
Reset FOUND flags per request; missing required components fail. Core imports no
HarfBuzz/FriBidi/UniBreak/Cairo/FreeType/FLTK dependency. Exports use namespace turjan.
