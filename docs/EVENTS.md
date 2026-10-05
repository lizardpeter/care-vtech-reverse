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

### `0x0101` — pre-unload release

The common resource shutdown path at `0xC926`:

1. clears mode/resource runtime state;
2. broadcasts **`0x0101`** through event dispatcher `0x1C278`;
3. immediately calls bulk object teardown `0x212BB`;
4. then broadcasts root-only event `0x0102`.

`0x0101` is handled by 79 recovered classes.  Typical handlers release
owned child handles through `0x21338`.  It is therefore a proven
**pre-unload / release-owned-objects** lifecycle event.

`0x0102` is intentionally left as a root post-unload callback for now; only
the bootstrap-created root descriptor `BB62` handles it.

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

## Events intentionally still numeric

Many `0x20xx` events are activity-specific messages such as round
progression, collisions, object completion, scoring, animation/audio
callbacks, and game-specific transitions.

They remain numeric until the sender and receiver sides agree on a semantic
name.  High-frequency examples still under active analysis include:

- `0x2034`
- `0x2004`
- `0x2016`
- `0x2028`
- `0x200B`

Likewise, `0x0103` is widespread but will remain unnamed until its common
send path is fully resolved.

## Reproducibility

```bash
python tools/event_vocabulary.py "...LOW.bin" -o build/event_vocabulary.json
```

The tool validates the key ROM instruction signatures, enumerates every class
receiver, and emits unresolved events ordered by class coverage.
