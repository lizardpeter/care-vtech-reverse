# Seed headless Ghidra with the ROM's verified class-method entrypoints.
# @category CareBears
#
# Args: <entries.txt> <seed-report.csv>
# This runs as a -preScript, before autoanalysis; no pseudocode invented.
from __future__ import print_function

import csv
import os
from ghidra.app.cmd.disassemble import DisassembleCommand
from ghidra.app.cmd.function import CreateFunctionCmd

args = getScriptArgs()
if len(args) < 2:
    raise RuntimeError("Usage: SeedCareFunctions.py entries.txt seed-report.csv")

entry_file, report_file = args[0], args[1]
listing = currentProgram.getListing()
fm = currentProgram.getFunctionManager()
memory = currentProgram.getMemory()
rows = []
seen = set()

with open(entry_file, "r") as source:
    for line in source:
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        entry = int(line, 0)
        if entry in seen:
            continue
        seen.add(entry)
        # Ghidra Address.getOffset is in bytes for this word-addressed ISA.\n        addr = toAddr(entry * 2)
        state = ""
        detail = ""
        if not memory.contains(addr):
            state = "unmapped"
        else:
            try:
                if listing.getInstructionAt(addr) is None:
                    cmd = DisassembleCommand(addr, None, True)
                    cmd.applyTo(currentProgram, monitor)
                fn = fm.getFunctionAt(addr)
                if fn is None:
                    command = CreateFunctionCmd(addr, False)
                    command.applyTo(currentProgram, monitor)
                    fn = fm.getFunctionAt(addr)
                state = "function" if fn is not None else "not_created"
            except Exception as err:
                state = "error"
                detail = str(err)
        rows.append((("0x%06X" % entry), state, detail))

directory = os.path.dirname(report_file)
if directory and not os.path.exists(directory):
    os.makedirs(directory)
with open(report_file, "w") as target:
    writer = csv.writer(target)
    writer.writerow(("entry_word", "status", "detail"))
    writer.writerows(rows)
print("Care Bears seed entries attempted:", len(rows))
print("Function entries recognized:", sum(1 for row in rows if row[1] == "function"))
