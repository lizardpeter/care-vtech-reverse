# Native Care Bears batches — provenance and limits

This reconstruction uses the **verified LOW ROM** (SHA-1 `a27f105fe32c3bfeb0ac4d745faafe1a12859045`),
with decompiler text retained at `analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz`.

## Counts and what they mean

- **80 prior direct functions:** original-state operations, compiled with isolated unit tests.
- **91 newly linked delegation functions:** exact Ghidra-visible ordered direct-call statements for **105 call sites**, with simple immediate and formal-parameter forwarding only. These **do not** implement the callees or prove the hidden µ'nSP ABI, particularly calls that Ghidra shows with zero arguments.
- **9 newly added standalone primitive functions:** 3 constant-return functions and 6 other finite state/memory/color functions, with C++26 implementations and tests.
- The allocator and earlier low-level helpers are separate modules; they must not be double-counted with the 80, 91, or 9.

`RetailNativeRouter` links delegates to previously compiled direct functions when their original word addresses match. For unknown targets it calls a supplied external provider and **fails explicitly** when unavailable. Integration has been tested with 0x017F34 -> 0x014A4E, which changes emulated RAM before three unresolved follow-up calls.

## Primitive provenance

| µ'nSP word | Ghidra SHA-256 |
|---|---|
| `0x0113A0` | `9783f8a147e5c6dd8c20915bac0b0d11b604cee6761dd7f664bf2011d41ebe99` |
| `0x027204` | `f82d430ae167bb5d15fdcac37cd3c38365b09093e3a5d34202e88c8669b31b3f` |
| `0x02B858` | `b401bed7c428ce749d157ce4884cf2adf1fde58af0abe901e3cf25cda72301a0` |
| `0x02B24A` | `286de2d1530fed211efd26f450c721e2e06904b5e196302a85b214ef2ca80869` |
| `0x016AA3` | `fc9b9939ed1831f0d61d59a7e5ef412e24a1b34b7da3a247439622c29e7b61b9` |
| `0x00FA12` | `31fe9cbb05f96d945713ecb4c57c26d09c3f08260845a6e80961b6863eaac027` |
| `0x012E6B` | `bf1b816d7e7d05655d57780ac54242ad48a33103822cbea6b789c9b5998e0236` |
| `0x025699` | `a92e54bf01c9a47aa29693d68796857ce12bbb819c8733fb99f16c57645452c2` |
| `0x01A30B` | `4a052654c1a68b6be4ef5d83e8835f1473b15cb621ce2671fcb9ba36bcbb0313` |

**Important:** These numbers do not represent percentage of the whole playable game. Generated C-like pseudocode is not full verified reconstruction. Unit-testing does not establish equivalence against cartridge execution. All object and RAM accesses are checked on the host for safety.
