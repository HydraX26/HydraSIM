# HydraSIM — Windows acceptance checklist (v0.8.0)

This is a manual test plan, not a record of successful Windows execution. The first sections refer to historical empty-library releases; the current release includes 29 editable types. Metadata-only regression fixtures are contained in CoreTests.cpp and are not published as libraries.

## Build

1. Extract the release into a new folder. Install Visual Studio's Desktop development with C++ workload, v143 x64 toolset and Windows SDK.
2. In ordinary PowerShell, run ` .\build.cmd ` (without the surrounding spaces). Do not use `dotnet build`.
3. Expect HydraDEV.exe, HydraPLANT.exe and HydraTrace.exe in `bin\x64\Release`. The build script executes the native empty-plant deployment smoke test. Check `.hydra\logs` on failure.
4. Open HydraSIM.sln in Visual Studio and verify that all three apps can be selected as startup projects.

## HydraPLANT: chart and revision workflow (no components required)

- Open HydraPLANT. The library should be empty. Offline and online both display Main, but the online label indicates that no revision has loaded.
- Compile the empty plant, load it online after confirming the trust prompt, and start simulation. Verify the online clock progresses.
- Use Chart > New chart to create `Utilities/Water` and `Utilities/Steam`. The tree should contain a Utilities folder; the offline tabs should show the new charts. The online tabs must still contain only Main.
- Select `Utilities/Water`, undo the last chart creation, redo it. The online clock and online chart list must not be changed. Select the corresponding tree nodes and tabs to verify navigation.
- Compile offline. While compilation is running, the previous online revision remains active. After preparation, verify the online tabs have not changed. Load online and verify both new tabs appear and the runtime time is retained.
- Create another offline chart, save the plant, and open the saved file. Verify its chart structure persists. The existing online revision must remain unchanged.
- Try deleting Main and adding a duplicate or invalid path; verify error trace entries and unchanged draft. Delete an empty non-Main chart and undo deletion.
- Use mouse wheel, middle-button drag and Chart > Fit both charts. Toggle snap and the raw source editor. Resize the window and drag the trace divider. The controls should remain usable at the minimum supported window size.
- Change the medium/time step and verify the offline change is recorded. Compile again and load explicitly; check the new revision.
- Search/filter, pause/resume and export the trace. Verify persistent log files retain earlier events.

## HydraDEV (no components required)

- Launch HydraDEV. It should open a blank definition and C++ source, with an empty variable grid. New should not publish anything.
- Resize the engineering window and open its session in HydraTrace. Validate a blank draft; verify the validation error appears in Trace. Close the app and confirm Libraries remains empty.

## Later testing with user-created components

Once the engineer authors and publishes their own types, repeat library refresh/search, drag/drop, object movement, grid snap, offline property-row edits, port expansion, physical wiring, cross-chart connection stubs, online value inspection and online tuning. Test occupied-port shrink rejection and nonempty-chart removal. Test state preservation with a user-created stateful component. These are not verified by the empty plant smoke test.

## Known limits

No Windows GUI execution or MSVC compilation was available in the delivery environment. Linux tests exercise the portable core and an empty native shared module. Direct2D and native Windows controls require verification on Windows. The GDI fallback is visually simpler and does not display cross-chart connection stubs. The current model is limited to 1,000 objects, 128 hydraulic nodes, one physical base cycle, configurable signal cycle multiples, and the linear/quadratic hydraulic network contract. There is no full dockable UI, advanced drag-resize symbol editor, virtual PLC integration, or equipment library.

## v0.4.0 visualization acceptance (requires a user-authored component)

No component is shipped; run the following only after creating your own definition and C++ behaviour.

1. In HydraDEV create variables and a component definition; add a basic primitive and a text binding via Visualization. Preview, select/edit, remove, save, reopen, and check the definition retains graphics. Try a missing field and out-of-bounds geometry; both must be rejected and logged.
2. For a variable-dimension definition, assign `I*` and/or `O*` anchors, preview at several allowed dimensions, and check exact-anchor overrides.
3. Add a window control bound to an online-tunable parameter and a read-only text display; verify that a read-only parameter cannot be bound as a control. Compile/publish your definition using existing workflows.
4. In HydraPLANT refresh libraries, insert your own object, verify basic symbol and anchors, create a cross-chart link if appropriate. Compile then load the trusted module. Verify offline edits do not change the active revision.
5. Open the online operating window, change the permitted parameter, verify the live value changes while offline remains unchanged; try an out-of-range value and check Trace. Close the window, verify runtime remains running if it was running before.
6. Verify native renderers on the target machine and check trace for graphics errors. No Windows GUI test was executed by the release author.

## v0.5.0 runtime acceptance

1. Run `build.cmd`; the core suite includes nonlinear network, reverse flow, closed branch, floating island, failed solve rollback, rate clock and settings round-trip tests. The native smoke test compiles only an empty plant.
2. In an empty HydraPLANT draft, use Medium / step to configure a medium identifier, temperature, heat capacity, conductivity, step and solver limits. Save and reopen. Check invalid values are rejected and traced without changing the prior valid draft.
3. Compile, load and run the empty plant. Enable the raw definition view; verify online cycle count and timing metrics update. Pause and single-step; the count should increase by one. Reset; time and metrics return to zero. The active revision must retain its settings until a new explicit load.
4. Change settings offline while the online runtime is running, compile, then load. Verify time migration and revision-specific settings. Review `.hydra/logs` and compiler logs.
5. After creating your own components, test a signal rate multiple of 3 with a known state integral. Verify held outputs, accumulated dt, dt=0 refresh semantics and reset of rate phase on deployment. Test your own linear/quadratic branch laws against independently calculated flows and deliberately isolate a pressure node; verify solver failure and pause without committing state. No equipment components or such end-to-end plant are shipped.

## UI v0.6.0

See `UI_v0.6.0.md` for the new native workspace, view modes, trace and rendering acceptance checks.

## v0.7.0: supplied components

The earlier no-component checks above describe the empty v0.6 baseline; this release supplies 27 types and three examples. From HydraPLANT, open the liquid process example, compile, load, switch online and start. Fit the chart if needed. Confirm that the inlet valve moves to 55%, its flow and the tank level change, and the linked indicators agree with live outputs. Open the valve's operating window; confirm Mode uses a selection list and shows Manual/Automatic labels. Change ManualPosition in Manual mode and check Trace. Switch offline, expand the tank port counts and compile; the online configuration must not change until loading. In HydraDEV, open Valve, inspect its variable units and source, run Test component defaults, duplicate as a new name, change a parameter default and Publish. Refresh the library in HydraPLANT. Confirm the original type still exists and the new type is available. The project is single-liquid only; the tank has shared bottom pressure, and dry/overflow limits intentionally stop the simulation.

## v0.8.0 thermal and separate-nozzle acceptance

- Build from PowerShell using `./build.cmd` (or `.\build.cmd`); native tests include the thermal example and all supplied component types.
- HydraPLANT: File > Open thermal mixing example. Compile, Load online, Online, Start. Inspect Mixer.Temperature, Vessel.Temperature, Heater.HeatRate and Display.Value. At four simulated seconds the portable reference run produced 310.022 K, 300.451 K and 1000 W respectively (the live display may be sampled at a different time).
- Stop or pause. Open the Heater operating window; Mode must be a non-editable selection list. In Manual mode, change Power and resume; the heat rate should respond. Automatic mode requires a linked PowerCommand signal.
- Offline, select the vessel. Properties lets you select an individual parameter or dimensions and rate. I1Height and O1Height are distinct. Change one, compile, and confirm the online model remains unchanged until Load online.
- HydraDEV: open Tank using File > Edit library component. General properties show separate pressure topology. Change nothing and run the default smoke test; then duplicate the component under a different name, modify the C++ and publish. New publication must appear in HydraPLANT after library refresh.
- Dry withdrawal and overflow must fail a candidate simulation step and pause with a trace diagnostic. An already-loaded v1.0 Tank state is not migrated to the v2.0 schema. Restart the simulation when upgrading from a prior version.

## v0.9.0 local virtual PLC acceptance

- Run `build.cmd`; the native smoke suite now builds and loads VirtualPLC and exercises a real TCP client on an ephemeral loopback port.
- File > Open virtual PLC example, Compile, Load online. While paused, Couplings > Load virtual PLC example mappings. Open the PLC task card, and use Test command locally to queue Sum.X1=3.5 and Sum.X2=4.5. Before Step the output remains zero; after Step Sum.Y is 8. The task card shows accepted/held/queued values.
- Start local Modbus TCP server (default 1502). Confirm an isolated local virtual client can read FC04 feedback and write FC16 complete REAL32 pairs. Stop server and verify the trace reports diagnostics. No remote interface is bound.
- Save the mapping; reset the plant and confirm mappings are cleared and listener stops. Reload the map explicitly. Attempt to map a connected input, read-only parameter or overlapping register; expect an error in Trace. Change offline chart only and compile; the old online mappings remain until the successful Load online operation.

## v0.10.0 engineering experiments and menu regression
- Build from a fresh extraction using build.cmd (ABI 2 requires regenerated modules).
- In HydraDEV verify File > Edit library component, New component wizard, Duplicate library component, and Engineering > Test component defaults; verify selection lists are not editable text.
- In HydraPLANT open ThermalMixing via File, Compile, Load online. Pause, Simulation > Capture snapshot. Single step several times, restore and compare all accepted values and simulation time; verify offline plant is unchanged.
- Start a trend for Vessel.Temperature, run, open View live trend; confirm graph and simulation clock update. Close, Stop trend, Export CSV; verify chronological rows and a maximum of 10,000 samples.
- Open VirtualPLC example, deploy and pause. Override Sum.X1 and Step; verify output. Release override and Step. Verify linked Ratio.X2 cannot be overridden. Load example mappings and confirm conflicting overrides are rejected.
- Export Signals Main chart as a .htpl, insert into a new chart with a unique prefix, inspect copied internal links and undo/redo; confirm online chart does not change until deployment.
- Check that File, Engineering, Couplings and new Simulation and Chart commands dispatch, including commands added after v0.6. Verify Trace records export/import, capture/restore, forcing, and errors.

## v0.15.3 controls and graphics (pending Windows verification)
- Launch HydraPLANT; verify title P153-PALETTES-04 and portal controls example action.
- Choose Controls and Graphic task tabs, insert an item using native drag/drop or double-click; verify selection, properties, position, save/reopen, undo and redo.
- Open ControlsAndGraphics, compile, load, select Simulation. Click the slider at 75%: verify Slider.Y=150 and both display fractions=0.75. Double-click Switch and verify Lamp.Active toggles. Double-click the timed button while paused; step until it expires, and retrigger. Open DigitalInput operating window and enter -23.75; verify the linked Digital.Value.
- Offline, change Heading text and dimensions; save, reopen, fit chart and verify the actual rendered text and bounds. Check both online and offline rendering, high DPI and narrow windows.
- Run Testing workspace scenario and native smoke tests. Record actual desktop evidence separately; portable success is not a Windows pass.

## v0.16.1 — Pending desktop acceptance

`Session::click` now invokes a command through `WM_COMMAND` when its button is hidden by the SIMIT layout, `Session::taskPage` selects the right-edge cards (old page 3, the PLC tab, no longer exists and selects nothing), and the navigation helpers skip the "New coupling" entry. The suite has not been run on Windows yet.

## v0.15.4 — Pending desktop acceptance
RUNTIME-001: declare an unassigned tag; create an empty chart; filter the Signals task card; drag the actual visible signal row to the canvas; verify stored connector and assignment; undo both edits. VIEW-001: open PLC connector example from portal. ENGINE-001: build the example via production MSVC compiler and run real loopback TCP connector exchange. Not executed in the Linux environment.
