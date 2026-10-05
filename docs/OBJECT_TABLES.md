# Serialized object/factory tables

The per-mode resource format contains **two distinct serialized object
sections**, both consumed by the common resource loader and both ultimately
feeding the runtime class/object system.

The earlier reverse only modeled the second section.  The complete census is
now:

- **287 objects** in optional `0x4443`-tagged sections across 17 modes;
- **476 objects** in mandatory `0x4643`-tagged sections across all 39 modes;
- **763 serialized objects total**.

## Resource-block anchor

Every public mode ID selects one resource block through
`0xADA7[mode_id]`.  The object sections begin at resource-relative word
offset **`0x12C`**.

See [`MODE_RESOURCES.md`](MODE_RESOURCES.md) for the code proof of the
mode-to-resource join.

## Optional `0x4443` section

17 of the 39 modes begin the object area with a compact five-word head:

```text
+0 field0
+1 field1
+2 object count
+3 class descriptor
+4 0x4443
```

The head counts as the first object.  It is followed by exactly
`count - 1` ordinary seven-word records:

```text
+0 field0
+1 field1
+2 field2
+3 field3
+4 field4
+5 class descriptor
+6 0x4443
```

A two-word trailer ends this section.

The count/stride invariant validates in all 17 modes.  Section populations are:

```text
06:13  07:8   08:12  09:7
0B:70  0C:88  0D:22  0E:6
12:12
14:8   15:9   16:8   17:8
21:5   22:5   23:2   26:4
```

The exceptionally large Share Bear populations (70 / 88) explain a large body
of mode-local objects that was absent from the first 0x4643-only census.

## Mandatory `0x4643` section

All 39 resource blocks then contain a seven-word `0x4643` section:

```text
+0 field0
+1 field1
+2 field2
+3 field3
+4 field4
+5 class descriptor
+6 0x4643
```

For the first record, field +3 is also the exact section object count.  The
loader then consumes precisely that many seven-word records.  A final
seven-word record with class=0 and marker=0 terminates the section.

All **39 / 39** embedded counts match the recovered record count.

## Proven field semantics

The first five ordinary fields are no longer completely anonymous.

Class `B3A8` in Color Champion provides direct code evidence:

- **field +0 = resource/object type ID.**  Its constructor reads the first
  serialized word and explicitly dispatches IDs `0x0431..0x0434`.
- **field +1 / +2 = X / Y placement coordinates.**  The constructor advances
  through the far record, reads these two words consecutively, and passes them
  together into the visual/object placement routine.  The data independently
  agrees: the four Color Champion objects use X=`0x60,0xA0,0xE0,0x120`
  with a common Y=`0x50`.
- **field +3 = per-object state/config value.**  It is read separately after
  X/Y and passed to the shared object-state service at `0xEF45`.  Its exact
  universal semantic name is still being narrowed because different classes
  use this field differently.
- **field +4** remains unambiguously present but is not yet assigned a
  universal semantic name.  It is frequently zero; special/header records
  also use `0xFFFF`.

The loader passes a far pointer to the serialized record into the class
constructor, which is why individual classes can consume the fields
differently while sharing the same record envelope.

## Construction loops

The common mode-resource loader beginning at `0xC021` contains **two
separate object-construction loops**.  Both ultimately call central object
creator `0x212CC`; this matches the two marker sections rather than one flat
table.

The loader uses SPG24x system DMA registers `0x3E00..0x3E03` to pull
resource words into working RAM while iterating the sections.

## Reproducibility

```bash
python tools/object_tables.py "...LOW.bin" -o build/object_tables.json
python tools/mode_resources.py "...LOW.bin" -o build/mode_resources.json
python tools/class_graph.py "...LOW.bin" -o build/class_graph.json
```

The next record-format target is field +4 and a more precise universal name
for field +3.  Those require following several classes with different uses of
the same envelope, rather than extrapolating from Color Champion alone.
