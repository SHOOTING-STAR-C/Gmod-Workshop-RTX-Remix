# Source effect textures

This developer tool converts the package's own glass and water colour atlases from DDS to VTF 7.2 for Source.
The same UVs address the same crack, impact, spray or wet footprint in both renderers. The original tag textures
and their hashes stay intact. The pile atlas uses a power-of-two width so Source accepts it.

Run with the LFS inputs present and Pillow 12.3.0 to reproduce these inputs.

```powershell
python tools/glass/source_textures.py --out out/tmp/source-effects
python tools/inputs.py import glass --root out/tmp/source-effects/glass/materials/nlglass/source=materials/nlglass/source
python tools/inputs.py import fixes --root out/tmp/source-effects/fixes/garrysmod/garrysmod/addons/rtx_water/materials/rtx_water/source=garrysmod/garrysmod/addons/rtx_water/materials/rtx_water/source
```

The converter reads only the named, compressed DDS files under `packages/glass` and `packages/fixes`.
It creates or replaces VTFs in the output folder. Regular package builds read the imported VTF files directly.
Exit 0 means success, 1 a conversion or file error and 2 an argument error.
