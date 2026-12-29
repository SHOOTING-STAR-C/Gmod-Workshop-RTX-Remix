# test_source_device.py

What the runtime does as it creates the D3D9 device that also has Source's shaders (`d3d9.gmodSourceShaders`), checked on
the committed patches without the fork's tree and without a game.

```powershell
python -m unittest discover -s tools/tests -p test_source_device.py
```

| Test | Checks |
|---|---|
| constants are put back where the code occurs once | builds and runs the fork's `test_source_constants.cpp` ([runner](runtime_patch_unit.py.md)) on made-up DLLs: the three bytes that the loader's recipe replaced in `shaderapidx9.dll` come back when the comparison's 32 bytes stand in the DLL's code exactly once, the page keeps its protection, and in every other case nothing is written |
| a marker counts for one build of the game | builds and runs the fork's `test_source_marker.cpp`: `garrysmod\data\native-loader\source-shaders.json` refuses Source's shaders only when it is complete, says so, and names the size and the time stamp of both loaded DLLs. A cut-off, foreign or older file refuses nothing. The reason reaches the log as one printable line |
| runtime, guard and recipe mean the same bytes | the runtime's two byte lists are those of [`render_recipes.cpp`](../../engine_guard/README.md) and of both `shader_constants_return_0` recipes in `packages/fixes/recipes/render-recipes.json` |
| the device restores them as it is created | in the device's constructor, before the game can set a constant, and only with Source's shaders |
| a refused build gets the device without shaders | shader model 0 before the vertex and pixel shader options take their default from it, one answer for the whole process, none before the game's own two DLLs are loaded |
| the guard writes what the runtime reads | [`source_marker.cpp`](../../engine_guard/README.md) and the runtime name the same file under the game folder and the same members in it |

The two compiled tests need Windows and the MSVC x64 Build Tools and are skipped without them. The fork's
`test_source_constants` also takes paths of the game's own `shaderapidx9.dll` files: it maps them without running them, applies
the recipe in memory and compares the code after the restore with the file's. Run it so after an update of the game.

`hunk_with(path, text)`, the new side of the hunk that adds a text to a file of the fork, is used by
[test_source_presentation.py](test_source_presentation.py.md) too.

Writes only a scratch folder under `out\tmp`, removed afterwards. Exit 0 when every test passes.
