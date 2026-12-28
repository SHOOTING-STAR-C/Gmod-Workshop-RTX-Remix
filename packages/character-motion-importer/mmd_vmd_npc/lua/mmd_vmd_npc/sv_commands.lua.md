# sv_commands.lua

The Animation Player includes this server script to build and play imported motions.
Playback owns the temporary collision bodies, sound, cameras and pose of each dancer.
Death removes the colliders immediately and leaves the body in the debris group. An
ordinary stop restores the living actor's hull. There is no standalone exit code.

The initiator's camera bridge drives the optional head turn before aiming the eyes.
Playback stop restores tracking without resetting the dancer to the start on death.
