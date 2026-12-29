# cl_clouds.lua

RTX Water loads this client module to prepare, update and draw bounded spray and bubble clouds.
It receives the position, velocity and timing of water events from `cl_white.lua`. In Source views
the same events use the spray and air VTF atlases. Source builds the mesh with the selected shader layout
and scales translucent spray cards to keep an overlapping column from obscuring the wave. Traced views
keep the original Remix tags. `C.Draw(inWater)` draws a camera of Source's water only what it can show:
the bubbles (true) or the spray (false). `C.Back` takes back the spray of a moment ago where the game has
thrown a splash of its own.

Source has no light for these cards. Each takes the light of the place where it is thrown
(`RTXWater.LightAt`, `render.GetLightColor`, one question for all clouds of a hit), and so does the mist: as
made in daylight, darker in the shade, never quite black.
There are no files, network writes, commands or process exit codes. Stopping releases its meshes.
