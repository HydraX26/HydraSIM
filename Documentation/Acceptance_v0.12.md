# Running HydraSIM acceptance tests

## Testing menu

Select any of the thirteen entries, choose a playback speed and run them from **Testing** in any application. An individual HTML page records each selected case. The combined button inventory runs when all desktop cases are selected. **Run all tests slowly** includes the native engine, compiler and deployment suite. The command-line acceptance script builds and checks the native suite before starting desktop playback.

## Windows desktop

Extract the complete archive to a writable Windows folder. Install Visual Studio 2022 or Build Tools with **Desktop development with C++**, the **v143 x64** toolset and a Windows SDK. Run from a signed-in, unlocked Windows 10 or 11 desktop. The runner opens, operates and closes its own HydraPLANT, HydraDEV and HydraTrace instances.

| Command from the solution folder | Work performed |
| --- | --- |
| `run-tests.cmd` | Build Release, run native tests, then exercise the three applications |
| `run-tests.cmd Debug` | Repeat with Debug executables |
| `run-tests.cmd Both` | Run Debug and Release and produce one combined report |
| `build.cmd Release` | Build the solution and run the native engine and deployment tests |

The console prints the path to **TestResults/&lt;run&gt;/report.html**. Every run gets its own directory. Each test case has a standalone HTML detail page. The summary and JSON include the configuration, action sequence, expected result, observed result and elapsed time where measured. Native numerical tests record the source assertion, source line and sample counts. A failed stage or missed main-window button produces a nonzero exit code.

The desktop driver uses native window handles scoped to its own process. It activates actual button controls, fills native forms and file pickers, sends chart gestures, and invokes commands identified in the application's menu. File comparisons, displayed fields, enabled controls, chart/tab counts, native snapshots and newly appended trace entries verify the outcomes. Each scenario launches a fresh process. An action timeout ends that scenario and the next scenario starts independently. A failed scenario attempts to capture its test window. The final coverage audit compares all instantiated main-window buttons, including page-specific buttons, against button receipts emitted by the application during the run. The report distinguishes activation coverage from workflow assertions.

| Desktop scenario | Observations |
| --- | --- |
| Click-to-wire regression | Click an output, an input and a visible pin label. Check both directions, cancellation, incompatible pins, undo, redo, visible wire pixels and a saved two-wire plant. PIN-RUNTIME-001 additionally deploys and observes an ADD output of 14. |
| Plant editing and round-trip | Open and save a plant, change views, create a chart, undo/redo, reject an invalid time step, edit a component, copy/paste, remove, connect and disconnect |
| Workspace mode matrix | All nine ordered transitions between Offline, Online and Compare, canvas visibility, draft preservation, cancel, chart selection, drag and undo |
| Deployment isolation | Decline trust, decline a stale build, explicitly accept the older revision, then compile and deploy the newer chart |
| Virtual PLC runtime | Compile a shipped plant, load it, step, start, pause and reset, record/export a trend, capture/restore/delete a snapshot, apply/release an override and queue a PLC command |
| Templates and examples | Open starter projects, export/import a chart and verify object and signal counts, check nonempty-chart removal and library refresh |
| HydraDEV authoring | Create and save a component, edit metadata and fields, add/edit/preview/remove a primitive, set an anchor, validate, compile, run defaults and publish |
| Source assistance | Select a declared Valve member, invoke SDK completion after a dot and cancel completion without changing source |
| Enumeration and compile recovery | Duplicate a library type, label and persist positional codes, reject an intentionally invalid source build, restore source and compile |
| Testing menu | Clear/select all, reject an empty selection, run only the viewer scenario, verify its report, then start and stop a slow repeat. |
| Standalone HydraTrace | Open a session log, filter by severity and text, export visible events, pause/resume, clear events, open a CSV and switch views. Separate scenarios launch HydraTrace from the plant and verify a distinct process and a responsive host. |

The isolated project under each configuration's **fixture** directory contains copies of Shared, Examples, Libraries and the three executables. Published test components, saved example edits, generated modules and UI traces stay there. **build.log**, **native-checks.tsv**, **desktop.jsonl**, compiler logs, exported files and any failure capture supply evidence for investigation. The standard build produces its binaries and native smoke logs in the extracted solution tree. Windows PowerShell orchestrates the tests. The three applications and the embedded test driver use native C++.

## Portable engine checks

On Linux with Python 3 and a C++20 compiler, run `python3 Tests/run-portable.py`. Set `CXX` to choose another compatible compiler. The script compiles the production model, generator, simulation runtime, thermal and hydraulic kernels, coupling server and test executable. It builds and loads native shared modules for an empty plant, the all-types plant, a wired ADD regression and the five shipped examples. It exercises time advancement, atomic failed deployment, pause/step/reset, rollback, migration, trends, overrides and local TCP exchanges. It also checks the portable workspace geometry and editor token/completion logic. Generated modules live in a temporary directory. Reports remain in TestResults.

## Acceptance boundaries

The supplied portable report records the executed Linux run. The Windows suite produces its own evidence on the target machine. Windows compilation, interactive controls, renderer output, mixed-monitor DPI and host-specific timing require Windows verification. Button coverage concerns application-owned main-window controls. The scenarios additionally exercise dialog actions, menu commands and representative combinations. Human task-completion time, discoverability, screen-reader use, multi-monitor appearance and arbitrary sequences require separate evaluation. The source does not claim complete HYD-SPEC-011 parity.
