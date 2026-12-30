# 0667. Handle each map reload separately

30 December 2026 UTC. PR #73. Extends [0664](0664-one-map-reload-per-click.md).

One map can have multiple packs. A reload can run its registration file again,
either immediately or in a timer, and one pack's error previously aborted the loop.

Call each handler through `pcall`, log failures and finish the list. In multiplayer,
collect the latest handler at the end of the click and once on the following frame.
The menu keeps the new handler. This needs no recurring poll. Single-player keeps
its console command.

Use the bar supplied by the menu hook while it is being built. Accept client
autoruns, hyphenated pack names and nested files in a pack folder. Leave commands
of unknown origin alone.
