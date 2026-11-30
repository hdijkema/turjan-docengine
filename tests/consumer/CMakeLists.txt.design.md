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
