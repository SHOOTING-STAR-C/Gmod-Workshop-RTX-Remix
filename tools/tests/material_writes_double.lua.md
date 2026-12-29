# material_writes_double.lua

Stands in for the companion's render guard in the harnesses of scripts that change materials, and loads the real
[`_nativeloader_material_writes.lua`](../../companion/nativeloader/lua/autorun/_nativeloader_material_writes.lua.md) behind
it. A renderer switch makes every material anew, and that script writes again what Lua had set on them. With the two
together a harness shows whether a script's values come back while tracing and stay out of Source.

```lua
local writes = dofile("tools/tests/material_writes_double.lua")
local SetTexture = writes.setter("SetTexture", function(material, key, value) ... end)  -- as scripts call it
-- the harness takes the values off its stand-ins, as the game's reload does, then:
NativeLoaderRenderGuard.ReplayMaterials(true)   -- true: path tracing, false: Source
writes.newMap()                                 -- forget all writes, as at the start of a map
```

A setter reports the file of its caller from the folder `lua` on, or the bare file name, as the game's guard does. The file
sets the globals `FindMetaTable`, `nlengineguard` and `NativeLoaderRenderGuard`, and `isvector` and `ismatrix` where the
harness has none. Load it after the harness's own `Vector`. Used by
[fixes_switch_harness.lua](fixes_switch_harness.lua.md), [player_body_harness.lua](player_body_harness.lua.md) and
[pseudoweapon_harness.lua](pseudoweapon_harness.lua.md). It writes nothing and has no exit code of its own.
