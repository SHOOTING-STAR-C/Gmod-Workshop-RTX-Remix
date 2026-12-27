# nativeloader_renderer.lua

Client autorun for the RTX Remix tab. Requires a local RTX session and a matching
[engine guard](../../../../../engine_guard/README.md) with the runtime's versioned renderer switch.
It registers nothing in an older package. `nativeloader_rtx 0` selects Source lighting and
`nativeloader_rtx 1` selects path tracing. `nativeloader_rtx_toggle` switches between them. This
client choice is not archived. It needs no Steam launch option.

The controller reads the submitted renderer and waits for it to acknowledge the request. It remembers
the current visibility and lighting settings and restores those exact values when returning or leaving.
It delays Source shadows until both time and frames have advanced. `NativeLoaderRendererChanged`
tells the sky and water controllers whether path tracing is on. Reversing the switch cancels delayed
work. A tiled poster keeps its existing view and VR uses path tracing. The controller writes no file,
changes no graphics preset and has no process exit code.

[Offline tests](../../../../../tools/tests/test_renderer_switch.py.md) and
[in-game test](../../../../../tools/qa/renderer_switch_probe.lua.md).
