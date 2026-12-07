# Installed core package contract

Find installed turjan-docengine core and compile public API use without source-tree
aliases, FLTK or optional components. Disable optional package discovery to prove
isolation when consuming the fully featured SDK.

## Character-format SDK boundary

The engine API is now 0.2.0 because Paragraph/TextEditor native layouts gained
character spans and view-local typing state. Consumers explicitly request 0.2,
preventing an old SDK from being selected under the same minor version. Rebuild
all static consumers. Core remains independent of GUI/shaping/renderer discovery;
no new dependency, normal-build download or persistent schema is introduced.

## Style definition SDK boundary

Managed styles change native document/paragraph layout. Consumers require Turjan SDK 0.3 and rebuild statically. Normal configuration remains offline. Typelior owns the new core-only style feature contract; source/installed consumers use the same authority.

## Font-resource SDK update

Static engine consumers now require turjan-docengine 0.3.1 for immutable font
resource replacement/variation inputs. Rebuild consumers consistently; no normal
configuration download or authored/persistent format change is introduced.

## Synthesis resource SDK

Require SDK 0.3.2 for immutable FontSynthesis inputs and rebuild static consumers.
Existing dependency/component discovery stays unchanged; no file format or
normal-build network/download dependency is added.

## SDK 0.4 integration

Appended engine character/shaping/layout/palette structures require consistently
rebuilt 0.4 consumers. Explicit package requirements reject older 0.3 archives.
Typelior's local CSS target includes the flat-scheme source; its installed ribbon
path requires compact-profile 0.3. Normal dependency discovery remains offline.

## Font tab and effect delivery (2026-12-01)

Require rebuilt Turjan SDK 0.5 for appended public character/shaping structures.
Core-only discovery remains independent of GUI, shaping and rendering dependencies; the
optional component requirements of this consumer remain explicit. Normal builds stay
offline.
## Book typography SDK boundary

Installed discovery requires SDK 0.6.0 and recompiles its grown character structs.
This remains a core-only consumer even against a full renderer SDK installation;
no GUI/render dependency leaks into the test executable.

## Paragraph/architecture increment (2026-12-02)

Require installed SDK 0.7; the fixture remains core-only even when consuming a full SDK.

## Paragraph pagination (2026-12-03)

Require SDK 0.8 so an older static package cannot satisfy the new public layout contract.

## Additive table API

Require SDK 0.8.1 before compiling the actual installed indexed removal calls.
The consumer remains core-only with no shaping/GUI/recovery dependencies.

## Preferred table widths (2026-12-04)

Installed width consumption requires SDK 0.9.0 because Table's value layout grew.
The consumer still requests only core and its transitive Unicode dependency.

## Structural tables, SDK 0.10 (2026-12-04)

The isolated installed-only consumer requires SDK 0.10 to match Table and TextEditor public layouts. Core discovery still excludes optional layout/render and FLTK dependencies.

## Logical grid queries, SDK 0.10.1 (2026-12-04)

Require 0.10.1 to check the new pure cell-query symbols from an installed-only
core package; no optional renderer/GUI dependencies enter this consumer.

## Spanning cells, SDK 0.11 (2026-12-04)

The installed-only consumer requires SDK 0.11 for revised public value layouts and new merge/split symbols.

## Vertical cell alignment (2026-12-04)

Require SDK 0.12.0 when qualifying installed public headers and static libraries; an older ABI cannot satisfy the updated Story contract.

## Row heights (2026-12-04)

Require SDK 0.13 to qualify coherent installed headers and static archives after public value-layout changes.

## Table sections 1.2/1.3: sizing and cell geometry

Require SDK 0.14 headers and archives.


## Cell text orientation (SDK 0.15 / writer 0.1.9)

Direct cell paragraph flows retain horizontal glyph/cluster shaping and a canonical
quarter-turn frame. Projection drives ink, hit/selection/caret, navigation and PDF;
nested tables keep independent direction. Host Cell properties uses private drafts
and conditional v17 complete ID records. See engine CELL-TEXT-DIRECTION.md for
exact/auto measurement, inheritance, clipping and current qualification limits.

## Repeated header increment (2026-12-05)

The installed standalone consumer requires SDK 0.16, verifying current public headers and exports.

See engine docs/TABLE-HEADERS.md and Typelior [table chapter](../../../FLTK/typelior/docs/ROADMAP.md#tables-table-editing-plan) for contracts, qualification and open flow limits.

## Table flow and insertion increment (2026-12-05)

Installed consumers require SDK 0.17.

## Simple row continuation increment (2026-12-05)

See [TABLE-ROW-CONTINUATIONS.md](../../docs/TABLE-ROW-CONTINUATIONS.md) for the complete
contract. SDK 0.18.0 adds opt-in row split permission and derived continuation/
logical-height fields. The private table_pagination module owns independent
whole-line cell cursors; layout owns measurement, page/header placement and final
border/clip resolution. Default rows remain intact and older source values keep
their semantics. Rebuild installed static consumers; no new dependency is added.


## SDK 0.19.0

The standalone installed core consumer requires the new model ABI minor version.
Older 0.18 discovery is deliberately incompatible; source and installed headers
and libraries must be rebuilt together. No GUI/layout dependency is introduced.

The installed-only core consumer requires SDK 0.19.3 and calls the new placement
symbol. Optional layout/GUI components remain unrequested.

SDK 0.20.2 qualification reads replacement flags from the installed header/library across replace, Undo and Redo, rather than only linking the replacement method.

## SDK 0.21

The outline property grows public style values. Export/package version 0.21.0 and installed-consumer minimum agree; rebuild all linked C++ consumers. Core discovery still excludes DOCX/layout/render dependencies unless requested.

## Mixed selection SDK boundary

Engine 0.22 adds canonical mixed-block selection commands and ordered paragraph
insertion. Writer 0.3 routes document selection/geometry to that authority. All
static consumers rebuild together; recovery/DOCX wire formats are unchanged.
The host adds core-only block-selection contracts and a serial native Ctrl+A/
physical-drag regression without private document fixtures.
