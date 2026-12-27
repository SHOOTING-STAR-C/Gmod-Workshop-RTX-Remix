# Rigid props in Source lighting

[raster-lighting.patch](raster-lighting.patch) extends the [draw cost build](../draw-cost/README.md).
Its input `source` tree is `a14a41c3f413880abd684ccca8b2580a16681b45` and its output is
`b0c4142f2567bbab97eae6acd6893dbd7d8fa22f`. The [full changed source](source/prop_fixes.cpp)
is under the [RTX fixes licence](../COPYING). [Build pins](../../../../../tools/ci/pins.json).

The studio hook normally forces hardware lighting on models with at most one bone. That is useful
for Remix geometry capture but turns a wooden barrel almost white when Source lights it. Read the
active renderer from the already loaded runtime. During raster draws, preserve the engine's
lighting result for both setup and the following mesh draw. Keep the existing large-mesh and flex
handling. Never read a queued draw's client entity. An older runtime takes the previous path.

Rebuild both engine lines with `tools/ci/build_modules.ps1 -Only fixes,fixes-classic` and import the
two DLLs with `tools/inputs.py import fixes`. [ADR 0597](../../../../../docs/decisions/0597-in-game-renderer-switch.md)
records the comparison with the stock renderer.
