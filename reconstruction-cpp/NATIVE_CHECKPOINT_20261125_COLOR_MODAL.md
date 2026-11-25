# Color Champion original modal and timer checkpoint — 2026-11-25

Native mode 13h now admits the original B7DD modal, Back 02950A and Zone
029580, using the live registry, sprite allocator and 2014/2015 broadcast
events. Original 015557/015588 player pause/resume gates defer sprite
ticks, restore human controller receivers and advance or restart the
pending animation without an additional movement step.

Original 0184E5/018643 round pause/resume saves six one-shot timers
(object slots 0,1,2,3,5,6), queries remaining logical duration via 026DF6,
clamps durations <=99 to 200, cancels the original slots and restores
one-shot timers on resume. The recurring reveal timer remains scheduled;
017F5A ignores timer events while paused. The background scroll remains
live, as it does not subscribe to the pause broadcast. Raw branch and
call sequences were checked against the verified two-chip 92180-US image.

## Local linked GCC 14 C++26 validation

Four complete sessions (Easy/Difficult x one/two players), seven modal
cycles each: reveal, music countdown, active deadline, mid-jump,
near-expiry deadline, score/lock interval, and next-round/rating hold.
All 28 pause/resume cycles, 32 completed rounds, four ratings, four fresh
rating replays, four selector exits/reentries and four difficulty exits
passed. The new test checks exact saved timer durations, unchanged
positions and score, live rendered frame changes, input ownership,
sprite count and heap integrity, and no external or blocked calls.
No synthetic game-state writes or injected events.

Recompiled regressions passed: 8 Color Champion multiplayer playthroughs,
one original startup-to-Color Champion playthrough, 18 Number Matching
playthroughs, 16 Alphabet Adventure and 16 Shape Sorter playthroughs.

## Boundary

This was a locally linked build of all 24 native runtime source units
and the existing bounded generated translation unit, not a verified
clean full-project CMake build. Windows execution and independent
original-hardware timing/audio comparisons remain outstanding.
