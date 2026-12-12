# Margin frame page assignments

frame_origin resolves the physical origin without modifying authored offsets.
margin_frame_pages resolves each margin-relative frame's exclusive bookmark into
its actual body line occurrence. The returned owning map feeds the next complete
layout pass, allowing a page-fixed frame to exclude earlier text on that page.
An anchor at the paragraph's end belongs to the final source line, including when
the paragraph spans physical pages; it must not match its first occurrence.

Each trial owns its map and uses the same immutable snapshot/font inputs. The
outer layout loop stops only when both page fields and frame assignments are
stable, otherwise throws at the bounded retry limit. No persisted caches, GUI
state, synthetic source paragraphs or font/page-specific offsets are introduced.
The current profile rejects nonbody margin anchors, mixed vertical margins and
two viable simultaneous wrap sides; those combinations are not silently flattened.
