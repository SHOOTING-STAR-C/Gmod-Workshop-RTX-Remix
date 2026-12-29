# 0647. Copies of the game leave each other's textures alone

- **Status** Accepted 2026-12-29, PR #64 review.
- **Scope** The [engine guard](../../engine_guard/README.md) (`window_messages.cpp`), package only.
- **Closes** what [0216](0216-the-runtimes-pipeline-handle-race-and-in-present-message-dispatch-fixed.md) left open: the
  messages themselves.
- **Goes with** [0634](0634-textures-stay-through-a-switch.md).

## Context

Garry's Mod's shader API makes a small hidden window under the game's window and marks it. By that mark the copies of a
Source game on one desktop find each other. A copy that creates its Direct3D device tells the others to release all
textures and buffers, and then to take them back. A reload of all materials, so each renderer switch, tells them to drop
a part of them. Each message waits for its answer.

- The running game stands still for a second or two, and what Lua had painted into render targets is black.
- A game that got the messages while it loaded a map crashed at its first picture of the world. The published package
  does that too: it ended in the first of three tries, with a script in the place of the second copy.
- A switch in one copy while another one was starting took 71.8 seconds, and the game crashed afterwards.
- "Release" and "take back" are seconds apart. In between the game has no buffers and hands out one small dummy instead.
  When a map load then brings the stored light of static props, the engine writes all of it over that dummy and over its
  own data behind it (`shaderapidx9.dll+0xba1f` and `+0xd871` are where it falls).

## Decision

1. **The guard takes the mark off that window** each time a realm opens, so no other copy finds it.
2. **From then on the window ignores "release" and "drop",** for a copy that found it just before. And the guard sends
   it one "take back" itself, for a "release" from before that. The engine does nothing with it when none came.
3. **During the reload of a switch the shader API finds no window.** A switch waits for nobody and leaves other copies
   alone.

## Alternatives considered

- **Dropping the messages in the game's main window,** as 0216 suggested: they never come there. They go to the shader
  API's own window and to no other.
- **Taking the mark off and nothing more,** the first version: a game that had been told to release a moment earlier was
  never told to take back. A test game ended that way on its way into the map. With only the first message sent, early in
  the start, that version ended at the same address, and this one went on, path traced.

## Consequences

- With it a game went on through three starts of a second copy, one of them during a map load.
- It protects the copy that has it. A copy with an older package or without one is still told when another one starts,
  also by a copy that has the package.
- From the creation of the device until the menu opens the mark is there.
- The plain game without the loader survived six tries of 40 messages each, sent by the same script. Crashes without RTX
  are on record as well ([report](../handover/crash-0xc0000005-report.md), cluster B). Why the game with the package
  ends more easily was not looked into.
