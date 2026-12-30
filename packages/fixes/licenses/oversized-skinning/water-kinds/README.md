# Which waters lie still

[water-kinds.patch](water-kinds.patch) follows [surface-pbr](../surface-pbr/README.md).
The source tree changes from `bf9d87aca53445f94c7b5a1771e54722742b7fc4` to
`6eabdadd403108ab8f295bfffca3637231b7af9b`. The [changed header](source/remix_option_policy.h)
is under the [fixes licence](../COPYING).

RTX Water tells the runtime which bodies of water of a map are pools or have a roof (`rtx.gmod.water.kinds`, runtime patch 0257,
[ADR 0713](../../../../../docs/decisions/0713-each-water-of-a-map-by-itself.md)). The option is text, so the policy
of what Lua may set gives it a form of its own: `none`, or eight numbers for each body with a semicolon between them. Any other
value is refused. The [regression](tests/remix_option_policy_test.cpp) names the option and values of both sorts;
[`test_lua_guards.py`](../../../../../tools/tests/test_lua_guards.py.md) compiles it.

Build with `tools/ci/build_modules.ps1 -Only fixes,fixes-classic` using [the pins](../../../../../tools/ci/pins.json).
Import both built fixes modules with `tools/inputs.py import fixes`.
