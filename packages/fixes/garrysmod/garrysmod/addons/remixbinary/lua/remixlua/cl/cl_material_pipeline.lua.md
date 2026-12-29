# Material pipeline model texture lookup

The RTX fixes read material names from a model's `.mdl` texture table during
the map scan. The reader bounds the header tables and C strings by the file's
actual size, then skips entries whose offsets cannot be read. A server map
with an incomplete static-prop model no longer makes the client Lua fixer
raise an arithmetic error; valid material names keep their previous lookup.

The materials of an entity that appears go through the Lua fixers a tenth of a
second later, at the end of a frame: asking the game for a material waits for its
render thread, which costs 15 ms and more in the middle of a frame and nothing at its
end. A frame bears a millisecond of them and at least one material, so that a
character of a hundred does not hold it up; a prop's few are done at once.

This script remains in the separately licensed RTX fixes payload.

A material with `$multipass` and `$envmap`, such as an antlion guard's or a wooden bench's, would be drawn a second time for
its reflection, added on top: Source's shaders need `mat_specular 1`, and the fixed ones then make that pass. Path tracing
has its own reflections and would trace the copy too, so the last fixer takes `$envmap` off such a material. Materials
without `$multipass` have no pass of that kind, and one without a base texture is left alone.

Switching renderers drops pending Lua batches, entity references and per-material fixer decisions.
Source lighting skips spawn timers and ignores any that finish during the switch. Returning to RTX
collects materials from the live map and its current entities. The native ToPBR cache and replacement
files stay untouched. The solid colour fixer (`cl_fix_solid_color_materials.lua`) paints and binds its
textures again, but keeps what it knows of the texture files: its check reads and unpacks a whole file, for
fifty materials in a frame. The commands `rtx_mat_clear` and `rtx_fixsolidcolor_clear` forget that too.
