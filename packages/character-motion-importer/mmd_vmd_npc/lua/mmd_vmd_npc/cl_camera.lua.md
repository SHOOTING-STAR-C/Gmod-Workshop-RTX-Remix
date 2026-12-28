# cl_camera.lua

Client camera playback samples the imported track in the dancer's starting frame.
Auto camera height uses the dancer's reference head height relative to 64 units, so it
does not follow each animated nod. With Z override, the view receives the grounding
correction too. The normal XYZ, pitch, yaw and FOV adjustments remain available.
The add-on includes this file. No command or exit code.
