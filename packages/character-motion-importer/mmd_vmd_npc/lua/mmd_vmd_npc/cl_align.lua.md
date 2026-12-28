# cl_align.lua

Client helper loaded after cl_music.lua. New local selections queue an optional timing
comparison against the motion's own sound. Two muted file channels supply timestamped
spectra. The client compares changes across six bands, requires agreement in two halves
and rejects ambiguous results. It tries longer excerpts when needed, up to 76 seconds
of audio. The search yields between frames. Only the personal offset is saved.
Changing or clearing a selection, saving a manual offset or leaving the map cancels
the match. Missing audio and low confidence keep the manual setting available. No
audio leaves this client. There is no standalone command or exit code.

Turning off automatic matching during a comparison also clears the manager's
progress text and closes the two private channels on the next Think.
