# Which waters lie still

[water-kinds.patch](water-kinds.patch) follows [surface-pbr](../surface-pbr/README.md).
The source tree changes from `4b9ae59b48fc182daca44d193a8c4ae4b8711d6b` to
`2290869877a2ecb6e8c7e0614da723b3113b9965`. The [changed header](source/remix_option_policy.h)
is under the [fixes licence](../COPYING).

RTX Water tells the runtime which bodies of water of a map are pools or have a roof (`rtx.gmod.water.kinds`, runtime patch 0257,
[ADR 0713](../../../../../docs/decisions/0713-each-water-of-a-map-by-itself.md)). The option is text, so the policy
of what Lua may set gives it a form of its own: `none`, or eight numbers for each body with a semicolon between them. Any other
value is refused. The [regression](tests/remix_option_policy_test.cpp) names the option and values of both sorts;
[`test_lua_guards.py`](../../../../../tools/tests/test_lua_guards.py.md) compiles it.

Build with `tools/ci/build_modules.ps1 -Only fixes,fixes-classic` using [the pins](../../../../../tools/ci/pins.json).
Import both built fixes modules with `tools/inputs.py import fixes`.
