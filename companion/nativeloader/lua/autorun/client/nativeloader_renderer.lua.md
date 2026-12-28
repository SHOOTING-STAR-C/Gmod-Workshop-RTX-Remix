# nativeloader_renderer.lua

Client autorun for the RTX Remix tab. Requires a local RTX session and a matching
[engine guard](../../../../../engine_guard/README.md) with the runtime's versioned renderer switch.
It registers nothing in an older package. `nativeloader_rtx 0` selects Source lighting and
`nativeloader_rtx 1` selects path tracing. `nativeloader_rtx_toggle` switches between them. This
client choice is not archived. It needs no Steam launch option.

The [home page](../../nativeloader/menu/renderer.lua.md) chooses the next map's renderer.
Source presentation starts before map setup completes. The normal shader barrier still applies.
With `SourceProfileV1` three saved client convars select the Source profile.

| Convar | Values from zero |
|---|---|
| `nativeloader_source_upscaler` | Follow RTX, off, DLSS, FSR |
| `nativeloader_source_quality` | Full resolution, quality, balanced, performance, ultra performance |
| `nativeloader_source_frame_generation` | Follow RTX, off, DLSS-G, FSR 3 |

`nativeloader_source_reset` sets all three to zero. The profile is applied as a unit. Full resolution
uses DLAA or FSR Native AA. The Source profile never writes the RTX preset. The controller requests
zero for an unsafe sample count or AA quality and waits for the engine before a switch. It never
restores a previous MSAA value. The player can set MSAA manually when Source is active with both
reconstruction and frame generation off.

The controller reads the submitted renderer and waits for it to acknowledge the request. It remembers
the current visibility and lighting settings and restores those exact values when returning or leaving.
It delays Source shadows until both time and frames have advanced. `NativeLoaderRendererChanged`
tells the sky and water controllers whether path tracing is on. Reversing the switch cancels delayed
work. A tiled poster keeps its existing view and VR uses path tracing. The controller writes no file,
changes no graphics preset and has no process exit code.

[Offline tests](../../../../../tools/tests/test_renderer_switch.py.md) and
[in-game test](../../../../../tools/qa/renderer_switch_probe.lua.md).

## Shader families

The optional `nlengineguard.SourceShadersV1` reports the installed family and whether this
Source visit has submitted a world draw using both 3.0 programs. After the native refresh the
controller sets `NativeLoaderDX9Active` and sends `NativeLoaderShaderChanged`. This permits
DX9 screen effects at the player's chosen level. `NativeLoaderSM3Active` additionally needs
the observed pair. Both flags clear when the return starts.
When returning, restore fixed-function materials before the sky, water and path tracer. A reversal
can precede a queued console command, so its saved value follows the change in that same queue.
On entry the water, model decals and skinning settings get a frame to take effect before the material request.
On return the controller suspends Source screen effects before requesting fixed materials.
It waits for the queued restores, sends the request to trace and waits for the runtime to
acknowledge a traced frame before servicing another Source request. The latest checkbox
choice still wins if it changes during that sequence.
The switch includes the two water cameras, expensive water, bloom and the skinning setting.
The shader model, map lightmap residency, bump maps and specular support stay available throughout.
[Implementation](../../../../../docs/decisions/0599-source-materials-on-the-live-device.md).

On `gm_csgoagency`, the Agency RTX remaster draws its own city and enforces its
visibility choices in `PreRender`. When the remaster is present, the controller
selects its stock mode before applying the Source settings. On return or map
exit it releases only the flag it set on the same instance. The remaster keeps
its saved settings and meshes throughout. See [ADR 0600](../../../../../docs/decisions/0600-agency-renderer-handoff.md).

The same handoff recognises remasters through their live `PreRender`
registration. On Construct and Flatgrass, an active settings timer is paused
for Source. The controller checks the timer's remaining time because the game's
pause function can return no value. The return to RTX rebinds map textures
and categories before tracing resumes. Exit skips all material edits.
[ADR 0628](../../../../../docs/decisions/0628-source-switch-recovery.md).
