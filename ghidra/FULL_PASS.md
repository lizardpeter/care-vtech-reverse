# Full headless Ghidra pass for Care Bears V.Smile

**Status (2026-10-13): COMPLETED for all Ghidra-identified LOW-ROM functions.**
Verified results: 1,145/1,145 ROM-derived entrypoint seeds accepted; Ghidra
discovered 1,264 functions total and exported actual pseudocode for 1,264/1,264
(0 reported decompiler failures). Full reproducible output, per-function SHA-256,
CSV manifest, and exact export logs are stored as the committed
`analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz` archive. See
[`analysis/ghidra_main_rom/README.md`](../analysis/ghidra_main_rom/README.md)
for the evidence, processor warnings, hashes, and remaining limitations.

## Inputs

- Verified US 80-092180 LOW (4 MiB), SHA1
  `a27f105fe32c3bfeb0ac4d745faafe1a12859045`.
- Ghidra with the [ghidra-unSP](https://github.com/lizardpeter/ghidra-unSP)
  processor (our fork, at `9b32102`)
  installed and recognized as `unsp:LE:16:default`. That SLEIGH module is
  imperfect and cannot be assumed to recover all indirect control flow.
- Python 3; shell script uses Bash, Linux or WSL.

The HIGH chip is not required to decompile the LOW code; it must eventually
be mapped into a separate 8 MiB logical cartridge view to resolve all cross-chip
data pointers. The standalone LOW code pass covers the currently classified
`0x8000..0x2BBFF` word range.

## Run

```bash
bash ghidra/run_full_headless.sh \
  /path/to/ghidra_11.4.2_PUBLIC \
  "/path/to/Care Bears - A Lesson in Caring 92180(US) [TWO CHIP] LOW.bin" \
  build/ghidra-92180 30
```

Install/build `ghidra-unSP` with Ghidra's extension build instructions
beforehand. A missing or unrecognized processor language is a hard failure;
do not import the file as x86 or generic DATA.

The runner verifies the ROM hash and produces:

- `seeds/entries.csv`, `seeds/entries.txt`: candidate original function
  entrypoints, including *indirect* class constructor/destructor/event handlers;
- `decompilation/seed-report.csv`: real Ghidra function creation outcomes;
- `decompilation/functions/<word-address>.c`: raw Ghidra pseudocode **only
  when actual decompilation completed successfully**;
- `decompilation/functions.csv`, `failures.csv`, `manifest.json`: audit;
- `decompilation/unmatched_candidates.csv`, `validation.json`: additional
  reconciliation against all candidate seeds;
- `care-ghidra-pseudocode.tar.gz`: pseudocode and audit artifacts with NO
  cartridge ROM content.

A function count is not a reconstruction-completion percentage. µ'nSP
segmentation, return-via-`pop sr,pc`, switch tables, and inferred
stack/register ABIs require manual validation against the original ROM.
Do not substitute automatically generated C stubs for failed decompilations.

## Incorporating results

Check `manifest.json` and `validation.json`. Commit the **derived**
`functions/*.c`, CSVs, and JSON metadata after validation. Do **not** commit
either original ROM, private transfer URLs, or an entire Ghidra project
containing the imported proprietary cartridge bytes.

The separate `reconstruction-cpp` tree remains the source for manually
verified C++26 reconstruction. Its coverage is not increased just because
Ghidra emitted pseudocode.
