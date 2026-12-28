# sv_active.lua

[active.lua](active.lua.md) includes the server controller after its shared settings and properties are ready.
It hooks character creation, hits, the physics gun and cleanup, drives the native simulation and hands the
body back to Source. The server loads the controller locally. It never sends this file to joining clients.
Its settings, inputs, state transitions and shutdown are described in the shared file's guide.

The removal timer and crowd cleanup check both the actual held limb and the selected Face Poser target. A stored snapshot on its own cannot keep a corpse forever.

The living NPC and the driven body release eye targets when Life takes over or tracking is switched off. The NPC ownership check retains its normal cadence between transitions.

The shot request follows the Life wound setting on a managed body, including cancelling an existing native target. Hit force and the hand-target safety check remain in force.

While awake the server filters steps from hidden NPCs. CanStep checks the current
balance, support and controller state at foot contact, including while carrying a body.

After a completed get-up the server checks the live torso, soles, speed, restraints and
NPC hull. A supported NPC blends directly from the physical pose. An agent still required
for balance counts the time since the original hit. A limb reaching its joint limit alone
does not end a free body's get-up while its torso follows the clip.

An upright, supported actor whose limb is still far from its target uses the staged
handoff in active_ways.lua. The clearance, speed and injury checks still apply.
