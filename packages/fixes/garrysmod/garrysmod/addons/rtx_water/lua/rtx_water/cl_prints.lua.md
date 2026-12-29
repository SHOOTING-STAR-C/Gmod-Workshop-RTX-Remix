# cl_prints.lua

The water client calls this module to track and draw drying footprints and wet marks. It uses contact
positions, surface normals and effect settings. During Source rendering it binds the wet VTF atlas
to the same mesh. The refraction of Source's water is not drawn them, for they lie on dry ground. Marks expire on their original clock. Clearing the effect releases the mesh.
No extra commands, file writes or process exit codes.
