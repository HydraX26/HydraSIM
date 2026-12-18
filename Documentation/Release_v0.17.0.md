# HydraSIM v0.17.0 — SIMIT manual parity pass

Build identity: `P170-SIMIT-01`. Baseline: v0.16.2. Reference: SIMIT Simulation Platform operating manual V10 and V11.

The order of work followed the chosen priorities: CTE behavior language, then simulation and coupling signals, then scripts, trends, macros and templates. FLOWNET/CHEM-BASIC was skipped on request.

Older project and component files may need to be saved again: the native module ABI is now version 3, so every plant is rebuilt on the next Initialize.

## Parity table

| Manual section | SIMIT function | HydraSIM v0.17.0 |
| --- | --- | --- |
| 7.7 | Behavior description: instruction-oriented approach, local variables, loops, if/switch, comments | Done. SIMIT text is translated to C++20 at publish or build time. |
| 7.7 | Functions (`FUNCTION … END_FUNCTION`, `(y1,y2)=F(x)`) | Done. A function with one output can also be called as `y = F(x)`. |
| 7.7 | Blocks (`BLOCK … END_BLOCK`), ordering by dependency | Done. Blocks and top-level equations are sorted by what they read and write. |
| 7.7 | States: `Z` previous value, `@Z` new value; continuous `$Z` derivative, `#Z` correction | Done. Continuous states use a 4th-order Runge–Kutta step per cycle. SIMIT uses Runge–Kutta–Merson, so results can differ in the last digits. |
| 7.7 | Equation-oriented approach: AND/OR/XOR/NOT, `{c: e; ELSE e}`, vectors `[i: a TO b]`, `[ALL]` | Done. |
| 7.7 | Enumerations `'Type.Element'` | Done. |
| 7.7 | Mathematical functions, `_trunc2*`, `_round2*`, `_characteristic` | Done. |
| 7.7 | System constants `_NAME _TA _ta _Time _PI _E _GRAVITY _t_*` | Done. `_load` reads 0 and `_scriptmode` reads False. |
| 7.7 | `_message`, `_printlog`, `Tools.*` | Done. Messages go to the Messages editor as incoming/outgoing entries. A `_printlog` that runs during initialization is not shown. |
| 7.7 | `_resetSimTime` | Accepted, but it only writes a warning. Reset the time from a script with `SIMTIME-RESET`. |
| 7.3 | Connection types with forward/backward signals, multiple-connection flag, UID | Done. Use `Port.Signal` in code. Links are checked by type and UID. |
| 7.3 | Enumeration types | Done (task card, Properties pane). |
| 7.3 | Parameter data types binary/analog/integer/byte/dimension/text/characteristic/enumeration | Done. |
| 7.3 | State types time-discrete/continuous, data types | Done. |
| 7.3 | Connector default visibility | Done. |
| 7.3 | Implicit interconnection with `{$Param}` default signals | Not done. |
| 7.3 | Data record handler (`WRREC`/`RDREC`) | Not done. It needs PROFINET data records, which PLCSIM does not provide. |
| 1.7.2 | Simulation load display; overload behaviour | Done. The load shows as a circle in the lower right and as a percentage. The simulation no longer pauses on overload. |
| 1.7.3 | Eight time slices, sub-time slices, base cycle | Done. |
| 1.7.3 | Operating modes asynchronous / synchronous / isochronous | Asynchronous omits cycles on overload. Synchronous lets the simulation fall behind real time. Isochronous behaves like synchronous; PLCSIM Advanced virtual time is not coupled. |
| 1.7.3 | Speed factor, multi step number | Done. |
| 1.7.4 | Snapshots at any time, stored in the project, loading starts the simulation | Done. Snapshot values are matched by signal name, so they still load after the project changes. |
| 1.7.4 | Backtracking | Done. |
| 1.7.4 | Activate changes while running | Already present: the revision is replaced and the state carried over. |
| 2.15.1 | Signal default (preassignment) | Done for PLCSIM stations. |
| 2.15.1 | Fixing signals | Done. Fixed values can be changed while the coupling runs. |
| 2.15.1 | Scaling types 0–18 (unipolar, bipolar, user-defined, temperature ranges) | Done. |
| 2.15.1 | Limiting | Done. |
| 2.15.2 | Signal table export/import (`#Signal properties;`) | Done, from the station tables' shortcut menu. |
| 2.15 | Split/combine signals | Combining word pairs into a DWORD is done. Splitting is not done. |
| 2.15 | Readback (OPC) | Not applicable: there is no OPC coupling. |
| 2.16 | Device faults | Not done. It needs SIMIT Unit/PROFINET hardware. |
| — | Forcing connected inputs (signal splitter) | Done. |
| 6 | Scripts: editor, time slice, block interface property, start/stop | Done. "Block interface" is stored but does not lock the interface. |
| 6.3 | All script instructions and functions | Done. `_SIMITVersion` prints "HydraSIM". |
| 5.1.2 | Message classes and message editor | Not changed. The Messages editor lists the session trace, including component messages. |
| 5.1.4 | Trends with several signals, trend editor | Not done. Trends still record one signal at a time. Scripts can record several signals with `PLOT`. |
| 3.4 | Macro component editor | Not done. |
| 4 | Templates and automated import | Not changed: template export and instantiation from v0.16 only. |
| FLOWNET, CHEM-BASIC, Basic library parity | — | Skipped as requested. |
| SIMIT Unit, OPC, PRODAVE, SHM, MCD, Plant Simulation, FMU, WIBU licensing | — | Out of scope. |

## Tests

The portable suite (`python3 Tests/run-portable.py`) passed all 38 runs on Linux. Three runs are new:

- **SIMIT behaviour language plant**: a SIMIT-syntax component with functions, blocks, a continuous state, enumerations, vectors, a characteristic, a text parameter and a complex connector to a second SIMIT component. It is compiled and executed, and the results are checked against the analytic first-order lag. The translator's error messages are also checked.
- **SIMIT scripts**: a script runs against the Signals example. It covers INCLUDE/BREAK, parameter setting, GO-FOR, FIX on a connected input, RAMP, GO-UNTIL, SAVE-IC, DIALOG and `_result`, STOP/STEP, PRINTF to a log and PLOT with PLOT-CYCLE rounding. Compile errors are checked too.
- **Core checks**: time slices and operating settings, snapshot files by signal name, coupling signal properties (scaling, limits, fixing, defaults, signal table round trip), and save/load of every new project and component directive.

The Windows UI was checked under Wine. It covers the HydraDEV language field, the Enumeration and Connection type cards, the Project manager time settings, the PLCSIM signal properties, and the script editor with syntax errors. Plant compilation needs MSVC, so online behaviour on Windows still has to be confirmed with `build.cmd Release` and the desktop acceptance suite.
