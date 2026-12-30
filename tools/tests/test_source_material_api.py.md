# test_source_material_api.py

The runtime asks the engine guard what a draw's material says about its tint and an eye's pupil
([ADR 0658](../../docs/decisions/0658-the-material-says-what-a-tint-is-for.md)). Both sides have the header with the
types. This test reads runtime patch 0252 and checks that

- `engine_guard/rtxmaterial_api.h` is the patch's `rtx_source_material_api.h`, byte for byte (line ends aside),
- the guard looks up exactly the two functions that the patch exports from `d3d9.dll`,
- the runtime falls back to what it did before when nobody answers.

```powershell
cd tools; python -m unittest discover -s tests -p test_source_material_api.py
```

Reads the repository only. Exit 0 when all pass, 1 otherwise.
