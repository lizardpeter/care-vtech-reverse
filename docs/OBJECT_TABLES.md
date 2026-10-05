# Serialized object/factory tables

A second large data-driven object layer is now recovered from the LOW data bank.

## Record format

There are **476 validated seven-word records**. Every record has a known class descriptor in word +5 and the constant marker **`0x4643`** in word +6:

```text
+0  field0
+1  field1
+2  field2
+3  field3
+4  field4
+5  class descriptor
+6  0x4643
```

The first five fields are intentionally left generically named until their owning loader is fully decompiled. Many later records look position/resource-like, but assigning coordinate or asset semantics prematurely would be unsafe.

## Group structure

The 476 records form **39 consecutive groups** at exact seven-word stride.

A useful internal validation is now complete: the first record of each group contains the group's record count in field +3. After recovering the previously missed 19-handler class `0xB06C`, **all 39 groups match their embedded count exactly**.

This is strong evidence that these are intentional serialized object/factory lists rather than coincidental class-pointer patterns.

The most frequently referenced descriptors in these tables include:

- `0xBB92`: 140 records
- `0xB2F6`: 91 records
- `0xBC6B`: 59 records
- `0xBBAA`: 21 records
- `0xBED2`: 19 records
- `0xBEA2`: 18 records
- `0xBEAE`: 18 records
- `0xB27E`: 11 records

## Large controller families

Five descriptors stand out as a tightly related 14-handler family:

| descriptor | instance words | records | constructor |
|---:|---:|---:|---:|
| `0xB101` | 29 | 4 | `0x11F49` |
| `0xB141` | 14 | 1 | `0x1FA1C` |
| `0xB181` | 27 | 1 | `0x16AB5` |
| `0xB1C1` | 22 | 3 | `0x136C4` |
| `0xB201` | 32 | 1 | `0x12B6B` |

They share most of the same `0x210x` and `0x201x` event vocabulary and are instantiated through serialized data rather than ordinary nearby constant calls. They remain a notable related controller family, but they are **not currently identified as the five Learning Adventure roots**. The actual five-way Learning Adventure branch is now proven at selector class `0xB448` in runtime mode `0x05`; these serialized classes require a separate linkage before receiving gameplay names.

Other large classes include `0xB27E`, `0xB332`, and `0xB3A8`, but the earlier grouping that also treated `0xB448` as a possible Learning Zone controller is retired. `0xB448` is now proven to be the **five-choice Learning Adventure selector**. The remaining serialized controller families are being left unnamed until their owning runtime modes/resources are directly established.

## Shared child class

Static class-creation analysis shows many of the large controller candidates create the same child descriptor `0xB7DD` from events `0x2102` and/or `0x2104`. `B7DD` itself implements the `0x210x` lifecycle family, making it a strong shared UI/service-object candidate rather than an activity root.

## Reproducibility

```bash
python tools/object_tables.py "...LOW.bin" -o build/object_tables.json
python tools/class_graph.py "...LOW.bin" -o build/class_graph.json
```
