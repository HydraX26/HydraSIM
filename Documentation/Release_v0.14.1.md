# HydraSIM v0.14.1 — stabilization release

Scope: repair existing engineering workflows before adding new capabilities. Baseline: v0.14.0. No new equipment, physical models, protocols, executable projects, ABI or project format changes. The Siemens V2607 manual remains the workflow reference; the parity register is not a completion certificate.

## Repairs and implementation ownership

| Problem | Repair | Source |
|---|---|---|
| Deleting a connected component required manual cleanup | Confirm affected wires and tags; remove incident wires atomically, retain tag declarations as unassigned; undo restores the entire draft | Engineering.cpp, App.cpp |
| PLC assignment removal was unnecessarily destructive | Unbind without deleting the symbolic name, address or encoding | Engineering.cpp, App.cpp |
| Visible cross-chart stubs were not selectable for disconnection | Hit-test the actual orthogonal route and local stub; align GDI fallback wire routing with chart routing | PinWiring.hpp, App.cpp |
| PLC-mapped parameter could be manually tuned | Runtime rejects conflicting manual writes, inspector explains ownership; default edits reject values not representable by mapped register encoding | Runtime.cpp, Engineering.cpp, App.cpp |
| Idle local TCP clients disconnected after five seconds | Wait for first header byte without a fixed idle deadline; retain bounded partial-frame receive and cancellation polling | ModbusServer.cpp |
| Filtered or sorted table could lose its selected identity after refresh | Preserve selection by symbolic name; refresh dependent views after edits and undo/redo; suppress unnecessary redraw | App.cpp |
| Coupling controls could be offered in invalid states | Disable Apply/Listen when draft and deployed revisions differ or tags are unassigned; retain runtime validation | App.cpp |
| Completion inserted a duplicate identifier suffix | Replace complete identifier, including suffix after caret; suppress suggestions in comments, literals and directives | SourceTools.hpp, SourceEditor.hpp |
| Save As could overwrite behavior shared by another component | Reject colliding behavior filenames referenced by another definition in the destination folder | Engineering.cpp, App.cpp |

## Verification evidence

Final portable run: 25 of 25 stages passed (including the expected-failure missing-wire negative control), process exit 0. The report contains actual subprocess logs and assertion records, not a GUI mockup. New checks cover transactional deletion, unbind/undo, route hit geometry, register representability, runtime parameter ownership, source overwrite protection, identifier replacement and actual local TCP traffic after an idle period exceeding five seconds. Previous native module, hydraulic, thermal, snapshot, template and coupling stages remain in the suite.

Windows/MSVC build and desktop tests have NOT been executed in this environment. No Windows GUI pass is claimed. DesktopTests.cpp contains additional scenarios; run these on Windows.

## Windows acceptance (must be executed before promoting this revision)

1. Run `build.cmd Release`; launch HydraPLANT, HydraDEV and HydraTrace. Run the existing Testing menu scenarios PIN-001, PLANT-001, PIN-RUNTIME-001, RUNTIME-001, EDITOR-001 and DEV-001, then the complete suite. Record actual results.
2. Create and wire components using the visible pins. Delete a connected object; cancel once, then confirm. Verify incident wires disappear, mapped tag remains declared/unassigned, unrelated elements survive, and undo restores the entire prior draft. Redo repeats deletion. Repeat on another chart. Check both direct and cross-chart stub disconnection by clicking the rendered wire; verify only the selected wire is removed.
3. In the coupling table, create and bind a tag, sort/filter, select it and use the context menu to remove its model assignment. Verify symbol, address and data type remain. Undo/redo, change selection, rebind, save/reopen. Confirm filtered deletion affects the intended tag. Check Apply and Listen are unavailable for unbound or stale drafts. Recompile/load the corrected configuration and activate.
4. Configure a PLC-owned online-tunable parameter. Confirm inspector and operating-window attempts to tune it manually cannot override PLC ownership. Send a valid TCP command, step, verify accepted feedback. Keep TCP connection idle for at least six seconds while paused, then read again. Stop listener and verify clean exit.
5. HydraDEV: place caret inside an identifier, invoke completion and select a field. Verify full identifier replacement, no duplicate suffix, and no completion in comments/strings. Save As to a separate safe location. Attempt a colliding source filename in a library folder and verify existing definition and source remain unchanged.
6. Check actual chart and coupling rendering at 100%, 150% and 200% Windows scaling, keyboard navigation, context menus and selection refresh. The GDI fallback has corrected wire geometry but is not feature-identical to Direct2D.

## Remaining limitations

Single local Modbus station, no PLCSIM Advanced adapter, no standalone movable I/O connector objects, no true project-local library packaging, incomplete chart routing handles/multi-selection/docking/controls/graphics/macros, partial monitoring and limited C++ completion. The Save As guard is not an atomic two-file save. Lexer-based completion is not full semantic IntelliSense. Visual parity requires real desktop acceptance and iteration. Do not mark the partial entries in the parity register completed based on this release alone.
