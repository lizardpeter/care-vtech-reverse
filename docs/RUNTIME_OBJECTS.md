# Runtime object/class system

The Care Bears code uses a data-driven object system rather than only direct function calls. This is a major reason that a direct-call graph alone does not expose all gameplay behavior.

## Object creation

The routine at µ'nSP word **`0x212CC`** is now identified as the central object/class instantiation path.

Its behavior includes:

1. registering/allocating a runtime object handle;
2. reading the class descriptor's instance-size word;
3. allocating instance storage;
4. storing the class/instance metadata;
5. invoking the constructor indirectly through a far-function slot;
6. returning the created object's runtime handle/state.

The constructor invocation uses the µ'nSP saved-context mechanism (`pop sr,pc`) rather than an ordinary direct `call`, which is why many important functions are absent from the original direct-call census.

## Descriptor format

Validated descriptors have this layout:

```text
+0  instance size, in 16-bit words
+1  number of event handlers
+2  pointer to constructor far-pointer slot
+3  pointer to destructor far-pointer slot
+4  event ID 0
+5  pointer to event-handler far-pointer slot 0
+6  event ID 1
+7  pointer to event-handler far-pointer slot 1
...
```

Each function-pointer slot contains two words:

```text
segment, offset
```

and resolves to the µ'nSP far word address:

```text
(segment << 16) | offset
```

This layout is independently validated across **78 descriptors** in the current US ROM.

## Current census

Static recovery currently finds:

- **78 validated class descriptors**
- **81 direct calls** to `0x212CC`
- **72 / 81** direct creation sites where the constant descriptor can be recovered statically
- **34 distinct classes** directly instantiated at those sites
- additional classes are reachable through indirect/data-driven paths

The most frequently direct-instantiated class is descriptor `0xB729`, with 11 direct creation sites.

## Bootstrap-created root object

The late bootstrap routine at **`0x2B9A5`** performs:

1. low-level/platform initialization;
2. call to startup routine `0x2405D`;
3. object creation using descriptor **`0xBB62`**;
4. entry into runtime routine **`0x240CA`**.

Descriptor `0xBB62` is:

- instance size: **10 words**
- constructor: **`0x24D27`**
- destructor: **`0x24D54`**
- event `0x2003` -> **`0x24D59`**
- event `0x0102` -> **`0x24DC9`**
- event `0x0001` -> **`0x24DE6`**
- event `0x0100` -> **`0x25005`**

Because this object is created directly by the top-level bootstrap immediately before the runtime entry, it is the current strongest **root runtime-controller class candidate**. The exact gameplay-facing name is intentionally left open until its handlers are correlated with menus/activities.

## Reproducibility

Run:

```bash
python tools/class_descriptors.py "...LOW.bin" -o build/classes.json
```

The next step is to recover event-ID semantics and build a class/event graph. That should expose the real Care Bears menu/activity state machines even when their control flow is reached only through indirect handler dispatch.
