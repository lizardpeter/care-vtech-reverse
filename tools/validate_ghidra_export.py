#!/usr/bin/env python3
"""Validate an actual Ghidra pseudocode export and report missed candidate entries."""
from __future__ import annotations

import argparse
import csv
import hashlib
import json
from pathlib import Path


def records(path: Path) -> list[dict]:
    with path.open(newline="", encoding="utf-8") as stream:
        return list(csv.DictReader(stream))


def validate(seeds: Path, output: Path) -> dict:
    seed_manifest = json.loads((seeds / "manifest.json").read_text())
    manifest = json.loads((output / "manifest.json").read_text())
    if seed_manifest["rom_sha1"] != "a27f105fe32c3bfeb0ac4d745faafe1a12859045":
        raise ValueError("Seed manifest does not match verified ROM")
    if manifest["language"] != "unsp:LE:16:default":
        raise ValueError("Wrong Ghidra processor " + str(manifest["language"]))

    funcs = records(output / "functions.csv")
    failed = records(output / "failures.csv")
    seed_report = records(output / "seed-report.csv")
    entries = {x["word"] for x in records(seeds / "entries.csv")}
    if len(funcs) != manifest["functions_attempted"]:
        raise ValueError("Incomplete functions.csv")
    successful = [x for x in funcs if x["decompiled"] == "1"]
    if len(successful) != manifest["functions_decompiled"]:
        raise ValueError("Count mismatch for decompiled functions")
    if len(failed) != manifest["functions_failed"]:
        raise ValueError("Failure count mismatch")
    if len({x["entry_word"] for x in funcs}) != len(funcs):
        raise ValueError("Duplicate Ghidra functions")
    for row in successful:
        path = output / row["path"]
        if not path.is_file():
            raise ValueError("Missing pseudocode " + str(path))
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if digest != row["sha256"]:
            raise ValueError("Pseudocode SHA256 mismatch " + str(path))
    present = {x["entry_word"] for x in funcs}
    missing = sorted(entries - present)
    summary = {
        "source_rom_sha1": seed_manifest["rom_sha1"],
        "candidate_entries": len(entries),
        "seed_recognized": sum(r["status"] == "function" for r in seed_report),
        "ghidra_functions": len(funcs),
        "decompiled": len(successful),
        "failed": len(failed),
        "candidate_entries_not_functions": len(missing),
        "decompilation_complete_for_identified_functions": (
            not manifest["monitor_cancelled"] and len(funcs) ==
            manifest["ghidra_functions_identified"]
        ),
        "note": "Pseudocode exists; behavioral equivalence NOT proven.",
    }
    (output / "validation.json").write_text(
        json.dumps(summary, indent=2) + "\n", encoding="utf-8"
    )
    with (output / "unmatched_candidates.csv").open(
        "w", newline="", encoding="utf-8"
    ) as stream:
        writer = csv.writer(stream)
        writer.writerow(["entry_word"])
        writer.writerows(([x] for x in missing))
    return summary


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("seeds", type=Path)
    parser.add_argument("decompilation", type=Path)
    args = parser.parse_args()
    print(json.dumps(validate(args.seeds, args.decompilation), indent=2))


if __name__ == "__main__":
    main()
