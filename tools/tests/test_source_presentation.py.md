# test_source_presentation.py

How the runtime presents Source, and what a visit to it leaves of RTX, read from the runtime patches as the whole series
leaves the files. No GPU.

The MSAA case checks that the effective request reaches the menu before a frame can be
reconstructed, both colour and depth are resolved for active water, and temporal processing
stays idle on a multisampled scene. The presentation test checks that the sample count is
read before handing off the frame and still gates the screen-effects copy.

```powershell
python -m unittest discover -s tools/tests -p test_source_presentation.py
```

| Test | Checks |
|---|---|
| generated frames of Source leave the V-Sync setting alone | `rtx_gmod_raster.cpp` writes no V-Sync option or state. The swap chain takes interval 0 while Source is presented with generated frames, known from the first frame of the visit on. The V-Sync box of the Remix menu asks for the generator that is in use |
| Reflex follows the generator in Source | each Source frame applies the mode, before any early return |
| only what RTX uses stays allocated | leaving Source submits the last commands, waits for the GPU, then releases the DLSS feature and the FSR context that RTX's own settings do not use. The DLSS Frame Generation feature goes after its presenter and that presenter's threads |
| Source holds the images that somebody reads | the reversed depth only for FidelityFX, the depth as it is only for NVIDIA's features, colour and history only for an upscaler. Some seconds after both are off none is left. An upscaler that neither Source nor RTX uses any more goes after the same time, and the one in use stays |
| splashes of the visit are over | the return drops the foam and the rings that waited for a traced frame, and those that lay on the water before the visit |
| the waves are uploaded within Vulkan's limit | no `vkCmdUpdateBuffer` for the water tables, which are larger than its 65,536 bytes |
| the frame's numbers and its copies | builds and runs the fork's `test_source_frame.cpp` ([runner](runtime_patch_unit.py.md)): the size of the copy for water as the game computes it for the window (256 at 640x480), how much depth tolerance later 3D needs against planes of every slope, which of the game's blits show the scene as it stands, and which later draws are screen effects. Built a second time with a tolerance of nothing, it has to fail |
| who uses a copy of the screen gets the finished picture | the scene that Source draws ends before a copy of the screen is painted back, read by a draw into another target, read back by a tool, or wanted because the screen is cleared (a halo), and the copies are made again from the finished picture. A copy alone leaves the scene open, and every further draw into the scene makes the copies before it old pictures: ARC9 copies the screen before every view model |
| the frame generator gets the screen effects | what colour correction, bloom and Lua's screen effects paint over the finished picture goes into the generator's picture without the interface as well, before the first draw of the interface, a cleared screen or the end of the frame. Without that FSR shows every real frame twice under a colour correction |
| a read before the scene does not settle the later ones | a copy or a readback before the frame's first draw of the scene leaves the rules above in force for the rest of the frame |
| 3D over the finished picture meets its depth | what is drawn in 3D after the scene, such as a halo, is let through where the scene's own surface lies, although the upscaler's offset is in its depth, and a smaller scene's depth is stretched to the screen |
| no power of a negative number | every `pow` in the water shader has a base that cannot be negative |

Uses `hunk_with` of [test_source_device.py](test_source_device.py.md) and [runtime_patch_text.py](runtime_patch_text.py.md).
The compiled test needs Windows and the MSVC x64 Build Tools and is skipped without them. Reads only `runtime/patches`, writes
only a scratch folder under `out\tmp`, removed afterwards. Exit 0 when every test passes.

These texts cannot show present modes, generated frames, the Reflex mode or video memory. That takes the built `d3d9.dll`
and a GPU.
