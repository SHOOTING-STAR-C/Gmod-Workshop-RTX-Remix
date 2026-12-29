# 0601. Draw the HTML main menu with the active shader family

27 December 2026 UTC. Accepted with pull request #64 and corrected in its review on 28 December.
Extends [0599](0599-source-materials-on-the-live-device.md)
and [0600](0600-agency-renderer-handoff.md). No published package had the fault.

The main menu has a background drawn by Lua and a separate, transparent HTML
page containing the navigation and footer. The page finished loading and
reported a visible panel at full opacity while only the background was visible.
With the dual shader device, the engine resolved `g_premultiplied` through
the programmable registry during fixed-function rendering. Neither fixed
catalog contained that name. The regular console and in-game spawn menu
use other materials and can work while the main menu is blank.

The [engine guard](../../engine_guard/material_mode.cpp) maps this name to
the registered fixed `UnlitGeneric` implementation alongside the existing
sky alias. The engine still supplies the texture, UVs and panel input.
The mapping applies only while the fixed family is active. The first module of the
guard that opens installs it, the menu's in most starts, else a game's. The interface's
materials that the game made earlier are made once more. In Source mode
the regular shader lookup remains in charge. The package keeps the game's
HTML files, Chromium settings, DirectX level and Workshop subscriptions intact.

Check the startup screen after the console closes. Require visible navigation
and footer controls before loading a map. A loaded page and a working Q menu
cannot establish that the main menu drew.
