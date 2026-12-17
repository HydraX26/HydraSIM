# HydraSIM v0.14.2 — Chart and tag stabilization

Baseline v0.14.1; reference: Siemens SIMIT V2607 operating manual, §§ 1.5, 2.13, 3.1–3.2. No new physical components, executable projects, protocols, dependencies, file formats or ABI changes.

## Repairs

- Cross-chart pin gestures: switch between offline chart tabs or navigation entries without cancelling a valid pending wire. Esc cancels; deleting/editing the model or leaving the engineering workspace cancels or invalidates it. The source must still exist and match its declared pin role. Existing direct and remote-stub routes are retained. (`App.cpp`, `PinWiring.hpp`)
- Chart view state: remember zoom and pan for each visited chart within the session; fit a chart on first visit. Clear offline view cache on opening a document, and online cache on deployment. Remove cached views for removed charts. (`Workspace.hpp`, `App.cpp`)
- Object rename: update both ends of all affected wires and model assignments of named PLC tags in one offline transaction. Preserve tag symbols, addresses and types. Reject duplicates and invalid identifiers. (`Engineering.cpp`, `Model.cpp`, `App.cpp`)
- Chart rename/move: update a declared chart and its nested chart paths and object placements atomically. Reject reserved Main, invalid paths, collisions and recursive moves. Right-click chart tabs/tree entries or use the Chart menu. Implicit folder-only nodes cannot yet be renamed directly. (`Engineering.cpp`, `App.cpp`)
- Consistent selection and UI refresh: invalidate stale object and pin selection after edits and library reload; refresh Signals, project manager, inspector and Used in project library view after opening/new/refresh. A pin click selects the corresponding object. (`App.cpp`)
- Tag drop: filter eligible direction before scoring hits so an incompatible overlapping pin does not mask a compatible target; require confirmation when moving an already-assigned tag. Reject incompatible assignments without modifying the project. (`App.cpp`)
- Update in-app help for cross-chart wiring and offline coupling workflow. Existing Modbus limitations are unchanged.

## Evidence

Final portable run: 27/27 stages passed, including expected-failure missing-wire control; 298 distinct assertion locations/labels, 36.88 seconds total stage time. See `TestResults/v0.14.2-portable/report.html` and `results.json`. The cross-chart native fixture uses renamed Source/Supply and a renamed receiver chart; compiled Sum.Y equals 14. Tests also cover reference remapping, invalid-name rejection, atomic failure, chart path collision, undo/redo, persistence, stale pins and view caching. Original numerical and TCP regressions retained.

**Windows build and desktop tests not executed.** The PIN-001 and PIN-RUNTIME-001 test source now additionally opens a two-chart fixture, uses real chart pin clicks with tab selection, renames the destination chart, checks the resulting draft, and saves and reads back both connections. The Windows acceptance path is not a recorded pass. The native portable cross-chart fixture is not a GUI test.

## Windows acceptance additions

1. Run `build.cmd Release`, then PIN-001 and PIN-RUNTIME-001 via Testing > Select and run tests. Check cross-chart connection in both directions, cancellation with Escape, rename, persistence and deployed output 14.
2. Pan and zoom chart A, open B, verify first-fit and independent zoom, return to A, and verify previous view. Repeat with online charts and 100/150/200% DPI. Verify no stale pin after object removal or library refresh.
3. Rename a wired component and a chart containing nested charts; verify unchanged tag symbols/registers and updated targets, save/reopen, undo/redo. Test a duplicate name and recursive chart move. A renamed object has a new runtime field identity, so state migration by name is not guaranteed after deployment.
4. Open a second plant with Signals and Used in project task cards visible; verify no stale objects or tags. Drop a tag on a compatible pin near a different pin; decline reassignment once and confirm it once. Test incompatible and occupied inputs.

## Still partial

No standalone movable PLC I/O connector objects, multiple virtual PLC stations, PLCSIM Advanced adapter, independent project-local library packaging, full route editing/multi-selection, docking, semantic IntelliSense, controls/graphics task cards, persistent snapshots or macro editor. This release intentionally closes specific defects rather than expanding physical functionality. Per-chart view state is session-only. Chart rename/move is limited to declared chart paths. No Windows acceptance is implied by portable tests.
