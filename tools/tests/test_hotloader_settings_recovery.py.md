# test_hotloader_settings_recovery.py

Runs [the Lua regression cases](hotloader_settings_recovery.lua.md) against the checked-out Model Hotloader, and compares all seven phrase catalogs for required labels and placeholders. Coverage includes versioned percentages, saved host preferences, exact model paths, explicit silent overrides, old EEER hooks, volley timing, network quantization, both player menus, nonverbal preview choices, enemy composure and guest permissions.

Run `python tools/lib/hidden_desktop.py --require -- python -B -m unittest tools.tests.test_hotloader_settings_recovery`, or run the project test script. Python reads the source and catalogs and starts LuaJIT for each case. The Lua cases are skipped when LuaJIT is unavailable. No field data or game is needed. Exit 0 on success and a nonzero status with the failed case otherwise.

Checks failed saves and retries, including error delivery, retained defaults, and repeated selection of the same saved profile.

The slider scenario also verifies bounded writes on a drag and flushing on shutdown and reload.
