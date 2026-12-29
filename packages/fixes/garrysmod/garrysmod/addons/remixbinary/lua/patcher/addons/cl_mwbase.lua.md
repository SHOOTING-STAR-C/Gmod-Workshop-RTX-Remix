# cl_mwbase.lua

The RTX fixes' patch for MW Base's sights (ADR 0439). MW Base draws them with the stencil buffer, which a path traced frame
does not have. The patch shows an aimed scope through a path traced window and draws lens, reticle and thermal picture
after the traced image. It also draws the gun as in play while it is being customized, because MW Base's highlights would
end path tracing before the gun.

While Source draws, MW Base does all of this itself: its own stencil, highlights and view blur. The return to path tracing
uses the patch again from the first frame.

Settings: `rtx_patcher_mwbase`, `rtx_patcher_mwbase_sights`, `rtx_patcher_mwbase_customization`. Status:
`rtx_patcher_mwbase_status`. No files, no exit code. Test: `tools/tests/test_mwbase_sights.py`.
