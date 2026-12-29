# test_glass_look.py

- Runs [`glass_look_harness.lua`](glass_look_harness.lua.md), also in its mode `source`, and the modes `falls`, `hanging`, `crumbs`, `grains` and `source` of
  [`glass_debris_harness.lua`](glass_debris_harness.lua.md) (skipped without LuaJIT).
- The bytes of a mesh for Source that the harness reads are those that `glass/native/tests/test_source_view.cpp` expects to be written.
- The glass part's materials ([`tools/glass`](../glass/materials.py.md), skipped without numpy): XXH64 against its published
  answer and, where `xxhash` is installed, against the repository's own reader; every tag is NOLOD with a hash of its own;
  every material belongs to a tag and to pictures that are made; the add-on draws only with tags that have a material; and
  what is laid on glass, and only that, stands in the package's `rtx.decalTextures`.

Reads the working tree only. `python -m unittest discover -s tools/tests -p test_glass_look.py`.

The package check also enumerates the Source VTFs and checks the add-on destination of each atlas.
