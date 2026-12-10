#!/usr/bin/env bash
# Real µ'nSP Ghidra decompilation pipeline; no copyrighted ROM committed.
set -euo pipefail

if [[ $# -lt 3 || $# -gt 4 ]]; then
  echo "Usage: bash ghidra/run_full_headless.sh GHIDRA_HOME LOW_ROM OUTPUT_DIR [TIMEOUT_SEC]" >&2
  exit 2
fi

GHIDRA_HOME="$(cd "$1" && pwd)"
LOW_ROM="$(realpath "$2")"
OUTPUT_DIR="$(mkdir -p "$3" && cd "$3" && pwd)"
TIMEOUT="${4:-30}"
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
SCRIPT_DIR="$REPO_ROOT/ghidra"
RUNNER="$GHIDRA_HOME/support/analyzeHeadless"

test -x "$RUNNER" || { echo "Missing Ghidra headless runner: $RUNNER" >&2; exit 1; }
test -s "$LOW_ROM" || { echo "Missing or empty LOW ROM: $LOW_ROM" >&2; exit 1; }
[[ "$TIMEOUT" =~ ^[1-9][0-9]*$ ]] || { echo "TIMEOUT_SEC must be positive" >&2; exit 2; }

# No ROM bytes leave the working machine. SHA-1 is validated by the seed tool.
python3 "$REPO_ROOT/tools/export_ghidra_seeds.py" "$LOW_ROM" --out "$OUTPUT_DIR/seeds"

mkdir -p "$OUTPUT_DIR/ghidra_project" "$OUTPUT_DIR/decompilation"
# Imports raw 4 MiB code/data chip with 16-bit word address 0 = file byte 0.
# The upstream ghidra-unSP language MUST already be built and installed.
"$RUNNER" "$OUTPUT_DIR/ghidra_project" care_bears_92180 \
  -import "$LOW_ROM" \
  -loader BinaryLoader \
  -loader-baseAddr 0 \
  -processor unsp:LE:16:default \
  -cspec default \
  -scriptPath "$SCRIPT_DIR" \
  -preScript SeedCareFunctions.py "$OUTPUT_DIR/seeds/entries.txt" "$OUTPUT_DIR/decompilation/seed-report.csv" \
  -postScript ExportCareFull.py "$OUTPUT_DIR/decompilation" "$TIMEOUT" \
  -analysisTimeoutPerFile 7200 \
  -max-cpu 4 \
  -overwrite \
  -log "$OUTPUT_DIR/ghidra-headless.log" \
  -scriptlog "$OUTPUT_DIR/ghidra-scripts.log"

python3 "$REPO_ROOT/tools/validate_ghidra_export.py" \
  "$OUTPUT_DIR/seeds" "$OUTPUT_DIR/decompilation"
# Deterministic archive: the same decompiler output gives the same hash.
tar --sort=name --mtime=@0 --owner=0 --group=0 --numeric-owner \
  -cf - -C "$OUTPUT_DIR/decompilation" \
  functions functions.csv failures.csv manifest.json seed-report.csv \
  | gzip -n -9 > "$OUTPUT_DIR/care-ghidra-pseudocode.tar.gz"
echo "Real Ghidra decompilation archive: $OUTPUT_DIR/care-ghidra-pseudocode.tar.gz"
