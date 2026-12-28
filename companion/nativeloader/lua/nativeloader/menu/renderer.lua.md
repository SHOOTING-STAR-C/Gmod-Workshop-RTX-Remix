# Map renderer

The loader runs this menu script on an RTX start. It installs two independent close buttons on the
home page. The diagnostics button works with loader 1.1.1. The Map renderer panel also needs the
engine guard's menu-only `LaunchRTXV1` and the runtime's Source profile support.

Choose **RTX Remix** or **Vanilla (Source)** before starting a map. The buttons change a process
preference. The menu keeps its own renderer. The normal Start New Game button still launches the
map. Both panels reappear at the next game launch. Reloading just the HTML page or disconnecting
keeps the current choice and both hide flags.

The timer waits for the menu HTML, reads the selected renderer and sends translated labels. The
page returns only a boolean to the fixed selection and dismissal functions. Loading and in-game
calls are ignored. No saved convars, files, cookies, console commands or exit codes.
