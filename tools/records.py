#!/usr/bin/env python3
"""records/functions.tsv: one status per original function, and STATUS.md.

Status ladder (docs/VERIFICATION.md):
  decompiled  Ghidra pseudocode exists (analysis/ghidra_main_rom corpus)
  compiles    a C++ reconstruction exists in the native library, unverified
  matches     proven identical to the cartridge code by tests/differential
A function kept below `matches` on purpose says why in `note`.

  records.py seed     write the first functions.tsv (refuses to overwrite)
  records.py check    fail if a row claims more than the code and tests show
  records.py status   regenerate STATUS.md from the records
  records.py proven REPORT...   every `matches` row is a match in a test report
  records.py promote REPORT...  compiles -> matches where every report row matches

`check` enforces: every `compiles`/`matches` function has a C++ definition;
every function with a C++ definition is at least `compiles`. The differential
tests themselves fail if any `matches` function does not match, so together a
record can never claim more than the evidence.
"""
from __future__ import annotations

import argparse
import collections
import csv
import sys
import tarfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from native_source_registry import inventory  # noqa: E402

ROOT = Path(__file__).resolve().parents[1]
RECORDS = ROOT / "records/functions.tsv"
STATUS = ROOT / "STATUS.md"
CORPUS = ROOT / "analysis/ghidra_main_rom/care-ghidra-full-corpus.tar.gz"
CPP = ROOT / "reconstruction-cpp"
LADDER = ["located", "named", "typed", "decompiled", "compiles", "matches", "integrated"]
FIELDS = ["address", "status", "evidence", "note"]


def corpus_addresses() -> list[str]:
    out = []
    with tarfile.open(CORPUS) as tar:
        for m in tar.getmembers():
            p = Path(m.name)
            if p.parent.name == "functions" and p.suffix == ".c":
                out.append("0x" + p.stem.upper())
    return sorted(out)


def native_addresses() -> set[str]:
    native, _forwarded, _partial = inventory(CPP)
    forwarded = inventory(CPP)[1]
    return {"0x" + a for a in native} | {"0x" + a for a in forwarded}


def read() -> list[dict]:
    with RECORDS.open(encoding="utf-8") as f:
        rows = [r for r in csv.DictReader((l for l in f if not l.startswith("#")), delimiter="\t")]
    return rows


def write(rows: list[dict]) -> None:
    with RECORDS.open("w", encoding="utf-8", newline="\n") as f:
        f.write("# One status per original function; see tools/records.py and docs/VERIFICATION.md.\n")
        w = csv.DictWriter(f, FIELDS, delimiter="\t", lineterminator="\n")
        w.writeheader()
        for r in rows:
            w.writerow({k: r.get(k, "") for k in FIELDS})


def seed(matches_file: Path, notes: dict[str, str]) -> None:
    if RECORDS.exists():
        sys.exit(f"{RECORDS.relative_to(ROOT)} exists; edit it instead")
    proven = {l.strip() for l in matches_file.read_text().splitlines() if l.startswith("0x")}
    native = native_addresses()
    rows = []
    for a in corpus_addresses():
        if a in proven:
            rows.append({"address": a, "status": "matches", "evidence": "tests/differential"})
        elif a in native:
            rows.append({"address": a, "status": "compiles", "evidence": "", "note": "not yet compared with the cartridge"})
        else:
            rows.append({"address": a, "status": "decompiled", "evidence": "ghidra corpus"})
        if a in notes:
            rows[-1]["note"] = notes[a]
    write(rows)
    print(f"seeded {len(rows)} rows")


def check() -> int:
    rows = read()
    native = native_addresses()
    errors = []
    seen = set()
    for r in rows:
        a, s = r["address"], r["status"]
        if a in seen:
            errors.append(f"{a}: duplicate row")
        seen.add(a)
        if s not in LADDER:
            errors.append(f"{a}: unknown status {s!r}")
            continue
        if LADDER.index(s) >= LADDER.index("compiles") and a not in native:
            errors.append(f"{a}: claims {s} but has no C++ definition")
        if s == "matches" and r.get("evidence") != "tests/differential":
            errors.append(f"{a}: matches needs evidence tests/differential")
    for a in sorted(native - seen):
        errors.append(f"{a}: C++ definition has no record")
    for a in sorted(native & seen):
        r = next(x for x in rows if x["address"] == a)
        if LADDER.index(r["status"]) < LADDER.index("compiles"):
            errors.append(f"{a}: has a C++ definition but is recorded as {r['status']}")
    for e in errors:
        print("records:", e, file=sys.stderr)
    print(f"records: {len(rows)} rows, {len(errors)} problems")
    return 1 if errors else 0


def report_rows(report: Path):
    """(address, status) for each row of a differential report. The status
    column is found from the report's header row (the direct report has a
    batch column before it, the delegate report does not)."""
    column = None
    for line in report.read_text(encoding="utf-8").splitlines():
        fields = line.split("\t")
        if fields and fields[0] == "address":
            column = fields.index("status")
            continue
        if not line.startswith("0x") or column is None:
            continue
        yield fields[0], fields[column]


def proven(reports: list[Path]) -> int:
    """Every `matches` row must be a match in one of the differential reports."""
    matched = set()
    for report in reports:
        for address, status in report_rows(report):
            if status == "match":
                matched.add(address)
    claims = [r["address"] for r in read() if r["status"] in ("matches", "integrated")]
    missing = [a for a in claims if a not in matched]
    for a in missing:
        print(f"records: {a} claims matches but no differential test proved it", file=sys.stderr)
    print(f"records: {len(claims) - len(missing)}/{len(claims)} matches proven")
    return 1 if missing else 0


def promote(reports: list[Path]) -> None:
    """compiles -> matches for every address whose report rows all match."""
    results: dict[str, set[str]] = {}
    for report in reports:
        for address, status in report_rows(report):
            results.setdefault(address, set()).add(status)
    rows = read()
    promoted = 0
    for r in rows:
        if r["status"] == "compiles" and results.get(r["address"]) == {"match"}:
            r["status"], r["evidence"], r["note"] = "matches", "tests/differential", ""
            promoted += 1
    write(rows)
    print(f"records: promoted {promoted} to matches")


def status() -> None:
    rows = read()
    counts = collections.Counter(r["status"] for r in rows)
    total = len(rows)
    lines = [
        "# Status",
        "",
        "Generated by `tools/records.py status` from `records/functions.tsv`; do not edit.",
        "",
        "| status | functions | share |",
        "|---|---:|---:|",
    ]
    for s in reversed(LADDER):
        if counts[s]:
            lines.append(f"| {s} | {counts[s]} | {100 * counts[s] / total:.1f}% |")
    lines.append(f"| total | {total} | |")
    lines += ["", "`matches` means proven identical to the cartridge code by the differential tests",
              "(docs/VERIFICATION.md). `compiles` means a C++ reconstruction exists but has not",
              "been compared with the cartridge yet.", ""]
    noted = [r for r in rows if r.get("note") and r["status"] != "compiles"]
    if noted:
        lines += ["## Notes", ""]
        for r in noted:
            lines.append(f"- `{r['address']}` ({r['status']}): {r['note']}")
        lines.append("")
    STATUS.write_text("\n".join(lines), encoding="utf-8")
    print(f"wrote {STATUS.relative_to(ROOT)}")


def main() -> None:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    sd = sub.add_parser("seed")
    sd.add_argument("matches", type=Path)
    sub.add_parser("check")
    sub.add_parser("status")
    pv = sub.add_parser("proven")
    pv.add_argument("reports", type=Path, nargs="+")
    pm = sub.add_parser("promote")
    pm.add_argument("reports", type=Path, nargs="+")
    a = ap.parse_args()
    if a.cmd == "seed":
        seed(a.matches, {})
    elif a.cmd == "check":
        sys.exit(check())
    elif a.cmd == "proven":
        sys.exit(proven(a.reports))
    elif a.cmd == "promote":
        promote(a.reports)
    else:
        status()


if __name__ == "__main__":
    main()
