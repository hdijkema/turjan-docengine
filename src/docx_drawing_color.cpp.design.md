# DrawingML solid-color normalization

read_drawing_color owns no resources: it reads one solid-fill node and the import
Context's theme RGB map. It resolves explicit srgbClr or supported schemeClr aliases,
then applies bounded HSL lumMod/lumOff transforms and returns opaque RGB.
The standard theme case 9BBB59 with lumMod=20000/lumOff=80000 yields EBF1DE, checked
independently in the synthetic OPC fixture and actual Word PDF fill color.

Unknown namespaces, missing theme colors, unsupported transforms and transparency
remain explicit issues; invalid transform magnitudes reject. Tint/shade are not
admitted as HSL transforms. Missing explicit RGB also rejects. Source XML and live
theme identity are not retained, and normalization is reported informationally.
Frame parsing owns admission of the surrounding shape. Existing C++ arithmetic
and package theme input are reused; no color framework/dependency is added.
