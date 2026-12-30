# test_surface_pbr.py

The surface converter of the fixes module ([ADR 0672](../../docs/decisions/0672-surface-pbr-from-names-and-pictures.md)): the
[patch](../../packages/fixes/licenses/oversized-skinning/surface-pbr/README.md) is among those the module is built with, and the
C++ test it carries (`tests/surface_pbr_test.cpp`) compiles with warnings as errors and passes, with the shipped network's weights when
they are unpacked from Git LFS.

`python tools\lib\hidden_desktop.py -- python -m unittest discover -s tools/tests -p test_surface_pbr.py` (about 20 seconds). It
writes below `out\tmp` and removes that again. Without the Visual Studio build tools the C++ part is skipped.
