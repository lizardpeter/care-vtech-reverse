# Export every Ghidra function's ACTUAL decompiler output and failures.
# @category CareBears
#
# Args: <output-dir> [decompiler-timeout-seconds]
from __future__ import print_function

import csv
import hashlib
import json
import os
from ghidra.app.decompiler import DecompInterface

args = getScriptArgs()
if not args:
    raise RuntimeError("Usage: ExportCareFull.py <output-dir> [timeout-seconds]")
output = os.path.abspath(args[0])
timeout = int(args[1]) if len(args) > 1 else 30
if timeout < 1:
    raise RuntimeError("Decompiler timeout must be positive")
functions_dir = os.path.join(output, "functions")
if not os.path.isdir(functions_dir):
    os.makedirs(functions_dir)

interface = DecompInterface()
interface.toggleCCode(True)
interface.toggleSyntaxTree(True)
if not interface.openProgram(currentProgram):
    raise RuntimeError("Ghidra decompiler could not open program")

functions = list(currentProgram.getFunctionManager().getFunctions(True))
function_rows = []
failure_rows = []
decompiled = 0
exceptions = 0
for index, fn in enumerate(functions):
    if monitor.isCancelled():
        break
    entry = fn.getEntryPoint().getAddressableWordOffset()
    name = fn.getName()
    path = "functions/%06X.c" % entry
    ok = False
    err = ""
    pseudocode_sha256 = ""
    try:
        result = interface.decompileFunction(fn, timeout, monitor)
        if result is None:
            err = "null result"
        elif not result.decompileCompleted():
            err = result.getErrorMessage()
        else:
            decomp = result.getDecompiledFunction()
            if decomp is None:
                err = "no decompiled function"
            else:
                pseudocode = decomp.getC()
                if pseudocode is not None and pseudocode.strip():
                    # Store exactly what Ghidra returned; no fake bodies.
                    payload = str(pseudocode).encode("utf-8")
                    with open(os.path.join(output, path), "wb") as f:
                        f.write(payload)
                    pseudocode_sha256 = hashlib.sha256(payload).hexdigest()
                    decompiled += 1
                    ok = True
                else:
                    err = "empty pseudocode"
    except Exception as exc:
        exceptions += 1
        err = repr(exc)

    function_rows.append((
        "0x%06X" % entry, name, "1" if ok else "0",
        path if ok else "", pseudocode_sha256, str(fn.getBody().getNumAddresses()),
        err.replace("\r", " ").replace("\n", " ")[:500]
    ))
    if not ok:
        failure_rows.append((
            "0x%06X" % entry, name, err.replace("\r", " ").replace("\n", " ")[:500]
        ))

interface.dispose()
with open(os.path.join(output, "functions.csv"), "w") as f:
    writer = csv.writer(f)
    writer.writerow(("entry_word", "name", "decompiled", "path", "sha256",
                     "body_address_units", "error"))
    writer.writerows(function_rows)
with open(os.path.join(output, "failures.csv"), "w") as f:
    writer = csv.writer(f)
    writer.writerow(("entry_word", "name", "error"))
    writer.writerows(failure_rows)

manifest = {
    "schema": "care-ghidra-real-pseudocode-v1",
    "language": str(currentProgram.getLanguageID()),
    "program_name": currentProgram.getName(),
    "image_base": str(currentProgram.getImageBase()),
    "ghidra_functions_identified": len(functions),
    "functions_attempted": len(function_rows),
    "functions_decompiled": decompiled,
    "functions_failed": len(failure_rows),
    "unexpected_exceptions": exceptions,
    "monitor_cancelled": bool(monitor.isCancelled()),
    "decompiler_timeout_seconds": timeout,
    "note": ("Every .c file is real Ghidra decompiler output. "
             "Successful output does not prove original source recovery, "
             "correct control flow, or retail behavioral equivalence. "
             "See failures.csv and seed-report.csv.")
}
with open(os.path.join(output, "manifest.json"), "w") as f:
    json.dump(manifest, f, sort_keys=True, indent=2)
    f.write("\n")
print(json.dumps(manifest, sort_keys=True))
