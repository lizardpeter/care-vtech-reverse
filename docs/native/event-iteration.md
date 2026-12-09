# Care Bears native reconstruction: event iteration and activity batch (2026-10-13)

## Evidence and scope

Original source: checked-in **actual** Ghidra pseudocode under
`analysis/ghidra_main_rom/functions/<WORD>.c`, backed by LOW ROM
SHA1 `a27f105fe32c3bfeb0ac4d745faafe1a12859045`.

This batch adds **13 address-specific native entrypoints**:

| Original µ'nSP word | Native reconstruction | Behavior |
| --- | --- | --- |
| 0x02111E | retail_02111E_first | Select class event handler by frame routing key or broadcast |
| 0x0211FF | retail_0211FF_next | Continue event dispatch in sorted-record order |
| 0x0217D5 | activity::fn_0217D5 | Conditional invalid-mode callback |
| 0x0217F2 | activity::fn_0217F2 | Conditional second invalid-mode callback |
| 0x021886 | activity::fn_021886 | Clean up two optional activity handles |
| 0x021BF0 | activity::fn_021BF0 | Lazily obtain activity handle |
| 0x021C11 | activity::fn_021C11 | Start/complete activity timing state and release handle |
| 0x021C56 | activity::fn_021C56 | Clear active marker and optionally obtain handle |
| 0x021DDF | activity::fn_021DDF | Forward selected animation operation with original constants |
| 0x021DEF | activity::fn_021DEF | Release resource handle and set null sentinel |
| 0x021E06 | activity::fn_021E06 | Conditional match action followed by release dependency |
| 0x021EBC | activity::fn_021EBC | Conditionally verify/callback then reset field 0xB |
| 0x021EE8 | activity::fn_021EE8 | Tick or trigger activity object state |

The event iterator preserves the original **descriptor handler pointer slot**,
the far target, the seven-word event payload, and the distinction between
broadcast versus 32-bit-key-targeted delivery. The new
`RetailObjectServices::dispatch_frame` invokes matching native handlers
through the *existing* heap lock/unlock path, propagating failures rather than
silently succeeding.

## Validation

Locally compiled C++26 with CMake in both Debug and Release; **five suites
passed in each configuration** (a sixth, for eleven activity handlers, was removed with them; see records/functions.tsv):

- retail_object_services_tests (includes end-to-end event frame routing)
- retail_event_iteration_tests (broadcast order, target selection, failure)
- retail_object_registry_tests (10,000-step independent randomized oracle)
- retail_hardware_leaf_batch_tests
- retail_native_router_tests

**Scope note**: This 6-suite local harness does not build the entire GitHub
repository's 14-suite CTest target. The latest GitHub Actions runner
availability was not independently rechecked as part of this batch.

## Unresolved retail details

- µ'nSP register-passing ABI for several external activity functions and exact
  argument forwarding through the external callback.
- The `DAT_1F10` cursor/wrap edge condition in 0x0211FF; standard monotonic
  broadcast iteration and direct-key routing are implemented.
- Ghidra's 0x021C11 timer/clamp path should be checked against emulator traces
  for overflow conditions.
- 0x021338 and its caller graph still need an exact retail-equivalent ownership
  release path, including queue unlink and global cleanup.
- Callback invocation is a **contract**, not proof all callees have been
  reconstructed, linked or behaviorally validated.
- Function compilation counts must not be represented as proof of a playable
  recompiled game or full original-code recovery.

Next goal: original event queue at 0x01C278 and ownership release at 0x021338,
connected to `RetailObjectServices` with retail-trace parity tests.
