# performance.lua

The client samples frame, physics and draw costs for the optional overlay.
Use `mmdhl_debug_toggle` to show or hide it and `mmdhl_debug_print 1` for console
reports. The `mmdhl_debug_report` command writes a JSON report under the local
`data/mmd_hotloader/diagnostics` directory. Live counts use `CarrierBodyCount`
with the local physics count as the fallback. Both periodic displays default
to off. A Lua include has no process exit code.
