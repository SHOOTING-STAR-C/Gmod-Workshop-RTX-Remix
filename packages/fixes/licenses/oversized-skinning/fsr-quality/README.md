# RTX FSR quality

[fsr-quality.patch](fsr-quality.patch) follows [raster-lighting](../raster-lighting/README.md).
The source tree changes from `b0c4142f2567bbab97eae6acd6893dbd7d8fa22f` to
`7b729e43634697bec851114183001abf402d740a`. The [changed header](source/remix_option_policy.h)
is under the [fixes licence](../COPYING).

The companion's RTX tab sets `rtx.fsr.preset` alongside `rtx.qualityDLSS`. It accepts one digit,
0 through 4. The runtime uses these for Ultra Performance, Performance, Balanced, Quality and
Native AA. Other FSR options stay outside this interface. The same validation covers the two
engine lines. See the [option verdict tests](../../../../../tools/tests/test_lua_guards.py.md).

Build with `tools/ci/build_modules.ps1 -Only fixes,fixes-classic` using [the pins](../../../../../tools/ci/pins.json).
Import both built fixes modules with `tools/inputs.py import fixes`.
