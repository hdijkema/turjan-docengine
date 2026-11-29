# Explicit standalone libunibreak packaging

Upstream 8.0.1 has autotools/NMAKE integration, without a CMake package. This small
standalone recipe compiles its unmodified C files, exports UniBreak::unibreak and
installs line-break headers/license. It is invoked only during explicit dependency
provisioning, never by an ordinary writer build. UNIBREAK_SOURCE selects the pinned
checkout; no source download or modification is performed here.

The full upstream C library is built so its own line/word/grapheme and incomplete-
sequence tests link unchanged. CTest runs against bundled Unicode 17 fixtures and
extra regressions. The production adapter only uses line breaking; core retains
utf8proc for Unicode 18 graphemes. The different data profiles must be explicit.
This package version describes the pinned 8.0.1 source, not arbitrary directory
contents; verify the checkout commit before provisioning. No portability claim
follows until this standalone build/test is exercised on that platform.
