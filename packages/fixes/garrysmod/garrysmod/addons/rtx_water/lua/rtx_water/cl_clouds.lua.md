# cl_clouds.lua

RTX Water loads this client module to prepare, update and draw bounded spray and bubble clouds.
It receives the position, velocity and timing of water events from `cl_white.lua`. In Source views
the same geometry uses the spray and air VTF atlases. Traced views keep the original Remix tags.
There are no files, network writes, commands or process exit codes. Stopping releases its meshes.
