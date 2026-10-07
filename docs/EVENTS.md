# Runtime event vocabulary

The 95 recovered class descriptors expose a shared event protocol.  The common
front-end and lifecycle events are now named from their send paths and handler
behavior rather than from numeric-pattern guesses.

## Controller/input events

The low-level input routine at `0x24A1C` translates the V.Smile controller
state into the following runtime events:

| event | semantic name | evidence |
|---:|---|---|
| `0x2101` | **OK / confirm** | internal button code 1; V.Smile OK action |
| `0x2102` | **Quit / back** | internal button code 2; menu handlers route to configured back/exit target |
| `0x2103` | **Help** | internal button code 3; handlers invoke help/instruction audio |
| `0x2104` | **ABC button / Learning Zone shortcut** | internal button code 4; selectors route into Learning Zone |
| `0x2105` | **directional input** | generated from joystick X/Y fields and carries direction bits |
| `0x2107` | **input release / neutral** | emitted when the combined button/axis state drops from nonzero to zero |
| `0x2108` | **hidden test gesture** | only `B4D4` handles it; argument 2 on main menu enters hidden sound-test mode `0x25` |

There is **no validated class handler for `0x2106`** in this ROM.

The physical four-button names are independently consistent with the V.Smile
controller protocol: OK, Quit, Help, and ABC.  In Care Bears, the ABC action is
also the front-end shortcut into the Learning Zone flow.

## Shared lifecycle events

### `0x0001` — update / service tick

Twenty-seven classes handle `0x0001`.  The root runtime controller and
activity controllers use it for ongoing state-machine work: timers, object
progression, input-dependent gameplay, and deferred transitions.

This is therefore named **update_tick** rather than a more specific
"frame-render" event; the exact scheduler cadence still needs timing proof.

### `0x0100` — new mode resources loaded

Event **`0x0100`** is emitted by the completed resource/video setup paths
(`0xC7FE` and its parallel path near `0x19F18`). At that point the PPU page
controls/scroll state and sprite enable have already been installed.

Only the root descriptor `BB62` subscribes to `0x0100`, through handler
`0x25005`. That handler performs the final root-side setup and then
immediately broadcasts `0x201A` to all new mode objects.

It is therefore named **mode_resources_loaded**.

### `0x0101` — pre-unload release

The common resource shutdown path at `0xC926`:

1. clears mode/resource runtime state;
2. broadcasts **`0x0101`** through event dispatcher `0x1C278`;
3. immediately calls bulk object teardown `0x212BB`;
4. then broadcasts root-only event `0x0102`.

`0x0101` is handled by 79 recovered classes.  Typical handlers release
owned child handles through `0x21338`.  It is therefore a proven
**pre-unload / release-owned-objects** lifecycle event.

### `0x0102` — current mode objects unloaded

The same shutdown routine makes the ordering exact:

```text
broadcast 0x0101
call 0x212BB          // bulk runtime object teardown
broadcast 0x0102
```

Only root descriptor `BB62` handles `0x0102`, at `0x24DC9`. That
handler advances/reset the root's pending transition state after the old
mode's object set has been destroyed. The event is therefore named
**mode_objects_unloaded**.

### `0x2003` — request runtime-mode transition

Event **`0x2003`** is a proven root-runtime command rather than an
activity-local message.

Only descriptor **`BB62`**, the object created directly by the late
bootstrap, has a `0x2003` handler (`0x24D59`). In contrast, the event is
broadcast from many independent menu, completion, and gameplay paths.

The sender ABI consistently supplies a target runtime mode together with a
transition-control word. For example, common completion helper `0x295EC`
chooses all-five-complete mode `0x24` or ordinary post-game mode `0x1E`,
pairs it with transition word `0x0804`, and broadcasts `0x2003`.
Persistence helper `0x29614` uses the same event for the
Funshine/Friend/Share/Tenderheart completion interstitial modes while adding
its own transition-control bits.

The root handler stores the request, initiates transition/teardown work, and
the later root/update path loads the selected 39-entry runtime-mode record.

Accordingly this event is named **request_mode_transition**. The individual
bits of the accompanying transition-control word remain numeric until their
visual/timing semantics are separately proven.

### `0x201A` — mode/object entry

After the root mode loader has constructed every object in the selected
runtime mode, root handler `0x25005` broadcasts **`0x201A`**.

Menu and activity handlers use it for initial selection, gameplay-state,
visual/audio, and child-object setup.  It is therefore the shared
**mode_enter / object-entry initialization** event.

### `0x2014` / `0x2015` — activate / deactivate

These form a matched lifecycle pair across about forty classes.

Simple handlers make the polarity explicit:

- `0x2014` writes an object's active/enabled field to **1** and larger
  handlers allocate/start active resources;
- `0x2015` clears the same field and releases/stops the corresponding active
  resources.

The shared front-end controller teardown also broadcasts `0x2015` before
destroying the current controller handle.

They are therefore named **activate** and **deactivate**.

## Complete mode-transition lifecycle

The shared runtime transition protocol can now be expressed as:

```text
0x2003  RequestModeTransition
   ↓
0x0101  PreUnloadRelease
   ↓
        bulk object teardown (0x212BB)
   ↓
0x0102  ModeObjectsUnloaded
   ↓
        select/load 39-entry mode record
        load resources / build mode object set
   ↓
0x0100  ModeResourcesLoaded
   ↓
0x201A  ModeEnter
```

This is the source-level backbone for reconstructing screen/activity changes in
C++26. The visual/timing bits carried by `0x2003` remain intentionally raw.

## Events intentionally still numeric

Many `0x20xx` events are activity-specific messages such as round
progression, collisions, object completion, scoring, animation/audio
callbacks, and game-specific transitions.

They remain numeric until the sender and receiver sides agree on a semantic
name. High-frequency examples still under active analysis include:

- `0x2004`
- `0x2016`
- `0x2028`
- `0x200B`

### `0x2034` — targeted object/resource command (narrowed, name still open)

`0x2034` has **21 class receivers** and more than forty direct send sites.
Fresh decode of generic receiver `BB92` constructor `0x26AD5` and handler
`0x26C78` now proves the targeting contract more precisely:

- `BB92` derives a compact receiver key from its resource/object type and
  stores it in instance field **+3**;
- the proven mapping is
  `0x045D→0`, `0x045E→1`, `0x0460→2`, `0x0461→3`,
  `0x8000→4`, `0x8001→5`, and `0x045F→6`;
- `0x26C78` compares the incoming `0x2034` target key against that field
  and returns immediately when it does not match;
- B4D4 menu traffic directly supplies target keys **4** and **5** plus
  dynamic keys. The previously noted values 4/5/6 are therefore **target
  keys, not proven subcommands**;
- matching receivers route through shared resource/audio/visual services such
  as `0xEEBE`, `0xEF45`, `0xDFF9`, `0xF23F`, and `0xF525`.

The remaining event payload words/action semantics are still open, so
`0x2034` remains a **targeted object/resource command bus** rather than
receiving a narrower source-level name.

### `0x0103` — audio slot released / cue completed

The hot 100-slot service `0xF330` is now proven to be in the audio path: it
routes `0x8000..` IDs through SunMidi playback `0x1C7D1` and other effect
IDs through `0x258EA`. Its slot-release path broadcasts **`0x0103`**.

The independent forced-release routine `0xF525` converges on the same
notification: it unregisters the active slot context, arranges event
`0x0103`, and then clears the slot tables at `0x065E/0x065F/0x0660` to
`0xFFFF`.

The receiver side is equally strong. There are **69 descriptor subscriptions
covering 64 unique `0x0103` handler functions**, and **62 of those 64 unique
handlers call back into `0xF330`** before the next known method entry. This is
the characteristic pattern of objects waiting for narration/effect completion
and then advancing or launching their next queued cue.

Accordingly `0x0103` is named **audio_slot_released**. "Released" is used
rather than only "natural playback finished" because the forced teardown path
emits the same event.

The related `0x0104` / `0x0105` notifications are emitted by the same
audio-slot service. `0x0105` has one class receiver (`B52C`); their exact
narrower meanings remain open.

## Reproducibility

```bash
python tools/event_vocabulary.py "...LOW.bin" -o build/event_vocabulary.json
```

The tool validates the key ROM instruction signatures, enumerates every class
receiver, and emits unresolved events ordered by class coverage.
