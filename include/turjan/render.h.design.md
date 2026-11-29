# Canonical rendering API

PageRenderer is the optional renderer component's concrete resource owner. It
accepts immutable LayoutResult geometry and exact retained FontFace inputs.
rasterize takes a page index, physical twip origin, pixel dimensions and pixels
per twip. Its owned packed RGB result can outlive the renderer. Dimensions and
allocation limits are checked before Cairo allocation; invalid requests throw.
write_pdf takes an explicit filesystem destination and embeds fonts/text mappings.
It may leave a partial file after IO failure; atomic saves belong to the host.

One renderer is confined to one thread. There are no GUI types in this API and no
shaping, pagination, system font lookup or document mutation. Source implementation
is render.cpp; the FLTK paged view and Typelior's independent output proof use it.
No tagged PDF, annotations, color fonts or rich-object painting is promised.
