# HydraSIM v0.15.4

## Build and open

Extract the complete folder to a writable Windows location. Install Visual Studio 2022 or its Build Tools with **Desktop development with C++**, the **v143 x64** toolset and a Windows SDK. Run `build.cmd Release` from the solution folder. It builds the three applications and checks native compilation, deployment and simulation. The executables are in `bin/x64/Release/`.

| Application | Work |
| --- | --- |
| HydraDEV | Define component fields and pins, edit C++ behaviour, draw symbols, compile and publish library components. |
| HydraPLANT | Place components, wire charts, set properties and operate the simulation. |
| HydraTrace | Inspect session diagnostics, filter and export events, and plot recorded or live trend samples. |

## Engineering workspace

HydraPLANT opens maximized at the Portal. Create or open a plant, or launch any included example. Project view returns to charts without changing the model. Double-click Project manager or the PLC station in the project navigation to open persistent editor tabs; click the Charts tab to return to chart editing. Close editor (or Ctrl+W) closes the current non-chart view only. Drag the horizontal divider above Properties to change its height; use the Properties toggle to hide or restore the pane. Side widths and properties preferences are saved on normal exit.

HydraDEV uses both the navigation tree and page tabs to select the component editor. The C++ behaviour page has a line-number gutter, existing syntax highlighting and metadata-aware completion (Ctrl+Space). Full semantic IntelliSense is not yet implemented.

## Wire two components

In HydraPLANT, use **Add object** to place a **Constant** and an **ADD** block. On the offline chart, click **Y** on the Constant, then **X1** on the ADD. A line follows the pointer after the first click. You can also start from the input, or click the visible signal name. Press **Esc** to cancel or use **Undo** to remove a completed edit. If several terminals occupy the same point, choose the intended one from the popup. Click compatible physical ports in the same way. For endpoints on separate charts, click the first pin, select the other offline chart tab, and click its pin. Each chart remembers its zoom and pan for the session. Right-click an object or chart tab (or press F2 when it has focus) to rename it. Connections and PLC tag references are preserved.

## Draw component symbols

In HydraDEV, open the **Basic symbol**, **Link symbol** or **Operating window** tab. Draw with the pen, pencil, line, rectangle, rounded rectangle, ellipse, polygon, star and text tools. Use **Nodes** to edit curve points, and set fill, stroke, width and order above the artboard. **Connector** drags a connector to a new position on the Basic symbol. Save or publish as usual.

Connectors are triangles: inputs point into the object and outputs point away from it. A connector is filled when it is wired or bound to a PLC tag. Symbols that use paths or stroke styles need this version or later to load.

## Run tests on the desktop

In HydraPLANT choose **Testing → Select and run tests…**. **PIN-001 · Wire signal pins on the chart** is preselected. Choose **Slow** and press **Run selected**. Keep the fixture window visible and leave the pointer free during playback. This case opens a disposable plant, clicks the displayed terminals, checks the visible wire and saves and reads back the two connections; then it connects pins across charts and renames a chart. It needs built applications and runs without compiling a simulation module. **PIN-RUNTIME-001** repeats the workflow and checks the deployed ADD result using MSVC.

Each of the thirteen cases has a stable ID. Select a row and press **Only highlighted** to isolate it, or use **Testing → Run all tests slowly**. The controller runs the selected cases serially at normal speed or with 0.8- or 1.6-second action delays. **Stop** requests cancellation at the next checkpoint. Menu-started runs supervise their worker and descendants. Six minutes without a progress update triggers a timeout.

Choose **Open report** for case pages and evidence. The run folder under `TestResults/` contains `selection.txt`, `run.log`, `desktop.jsonl`, and `case-matrix.tsv`. The matrix lists every case and its selection, status and observation count. A pass in the controller requires a clean worker exit and a matching complete matrix. The full desktop run also audits button-handler receipts. See `Documentation/Verification_v0.12.1.md` for the source comparison and evidence limits.

For a command-line acceptance run, use `run-tests.cmd Release` or `run-tests.cmd Both` for Debug and Release. On Linux, run `python3 Tests/run-portable.py` for the portable engine suite.

## Record and view a trend

Load a compiled plant, choose **Simulation → Start trend recording…**, select the online field and sample interval, then step or start simulation. **Simulation → View trend in HydraTrace…** opens the graph for that session. Closing the viewer leaves the simulation running. **Trace → Open session in HydraTrace…** opens its events. HydraTrace also runs directly and can open a saved log, exported CSV or current session trend. The recorder retains the latest 10,000 committed samples.

The distribution includes 42 editable component and palette types and six example plants. The runtime simulates a constant-property incompressible liquid, heat transport and local virtual PLC coupling. Native components execute trusted C++ code. See the engineering notes in Documentation and the included LICENSE.

### Project component libraries
Save a plant, then use the Components tree context menu to copy selected or all used types into its sibling `.hplant.library` directory. Project definitions override matching shared types for that project. Save As clones the directory; move it together with the `.hplant` file. New shared types publish under Libraries/User or explicitly Libraries/Global.

### Chart controls and graphics
Open the Controls and Graphic task cards, insert items, then wire control pins in Project view. Use **Open controls and graphics example** on the startup portal for a ready-made panel. Compile, Load online, select Simulation. Double-click switches and timed button; click the slider track or open its operating window. Double-click Digital input to edit its value. Offline graphic properties include width, height, style and text.
