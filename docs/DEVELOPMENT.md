# Build and package development

CMake >= 3.24 and C++20 are required. Core uses utf8proc >= 2.12 and threads.
Normal configuration downloads nothing and enables no GUI language/toolkit.
SDKs are explicitly provisioned with CMAKE_PREFIX_PATH or package DIR variables.
The local utf8proc hints cover workspace and shared dependency directories.

```bat
cmake -S . -B build/core -G "Visual Studio 17 2022" -A x64
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
cmake --install build/core --config Release --prefix build/install-core
```

Options TURJAN_BUILD_SHAPING, TURJAN_BUILD_LAYOUT and TURJAN_BUILD_RENDERER default
OFF. Renderer implies layout, which implies shaping. Set TURJAN_BUILD_RENDERER=ON
for full headless output and supply HarfBuzz, FriBidi, UniBreak, FreeType and Cairo.
FriBidi_ROOT/CAIRO_ROOT identify the qualified static SDKs; other packages use the
normal prefix/DIR mechanism. Source/data qualifications retain their original pins.

The Windows full SDK currently lives in build/install-full; the minimal SDK in
build/install-core. tests/consumer independently consumes only installed headers
and exports. Core from the full SDK is configured with every optional dependency
disabled to prove package isolation. Typelior hosts the model/editing/structure,
shaping, layout/PDF, native viewport and recovery integration/reference scenarios.

The shared libunibreak standalone wrapper now lives in cmake/libunibreak; its
explicit upstream source is unchanged. Reconfigure caches whose source home moved.
No generated source or fixture is a maintained engine implementation.

Every maintained source/CMake/header has an adjacent design. [MODULES.md](MODULES.md)
links their responsibilities and contracts. Windows/MSVC is qualified so far;
other platforms, all-open compiler distribution, clean-machine packaging and
representative long-document performance remain release gates.

## Extraction evidence

Windows x64/MSVC Release: minimal and full engine contracts 1/1 each, isolated
installed core 1/1 with optional discovery disabled, independent widget contracts
2/2 and legacy consumers 1/1 each. Typelior source and installed app suites pass
9/9 each; model 3/3, shaping 1/1, layout/PDF 5/5 and native viewport/input 3/3.
The immutable synthetic pre-extraction SQLite fixture preserves all 1,389 canonical
bytes on decode/re-encode. [Current progress](../../FLTK/typelior/docs/PHASE4-PROGRESS.md)
records exact scope/remaining limits. The original standalone Unicode wrapper cache
was reconfigured to its new source home and passes 6/6.
