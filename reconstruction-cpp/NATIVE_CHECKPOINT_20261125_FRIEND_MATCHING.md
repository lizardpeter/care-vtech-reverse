# Friend Bear Matching native foundation — 2026-11-25

Recovered original 0219AF shuffled objective generation, including the
unshuffled lookahead item, the Easy status nibble branch, and the 9/15
pair objectives. Expanded the existing channel-zero 027370/0272F6
iterator to the three additional original sizes (9, 15, 26).
Recovered the scalar 021825 constructor initialization, 021B9E six-icon
bank positions and payloads, and 01F783 pair progression/notification
codes (0 ordinary, 1 refresh after three pairs, 2 final completion).

Reconstructed original B8C1 display/attached-icon, BE55 pointer,
BCE3 feedback actor, BA80 bonus and ordinary B5FB falling parent
constructors, using original sprite groups and frame data. Parent/child
construction emits the original 200E payload. Velocity initialization
uses table 2:D463 and the hardware-counter parity.

## Local GCC 14 C++26 validation

Optimized and ASan/UBSan builds passed against the verified cartridge:
458,752 full permutations (all seeds, seven sizes); 196,608 decks
(all seeds, three settings/status cases); 704 display banks;
8,448 scalar correct/incorrect contacts and 13,248 real sprite
constructions. Tests exercise original sprite transfer and removal
through a bounded test router, not the live object registry.

## Boundary

This is not a playable Friend Bear mode. The 021A90 timed spawn loop,
B5FB movement and collision, child activation/teardown, feedback events,
controller and original mode admission still require integration.
The test supplies contact identities and removes temporary test objects
explicitly. Permutation tests establish exhaustive uniqueness and range,
not independent instruction-by-instruction equivalence for every seed.
