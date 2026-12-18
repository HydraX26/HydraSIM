# HydraSIM v0.17.0

## Build and open

Extract the complete folder to a writable Windows location. Install Visual Studio 2022 or its Build Tools with **Desktop development with C++**, the **v143 x64** toolset and a Windows SDK. Run `build.cmd Release` from the solution folder. It builds the three applications and checks native compilation, deployment and simulation. The executables are in `bin/x64/Release/`.

| Application | Work |
| --- | --- |
| HydraDEV | Define component fields and pins, edit C++ behaviour, draw symbols, compile and publish library components. |
| HydraPLANT | Place components, wire charts, set properties and operate the simulation. |
| HydraTrace | Inspect session diagnostics, filter and export events, and plot recorded or live trend samples. |

## SIMIT manual parity (v0.17.0)

Release notes with the full parity table: `Documentation/Release_v0.17.0.md`.

- **Behavior description in SIMIT syntax (CTE 7.7)** – HydraDEV creates new components in the SIMIT language: Functions, Initialization and Cyclic calculation pages with `FUNCTION`/`BLOCK`, `@Z`/`$Z`/`#Z` state access, continuous states (Runge–Kutta), enumerations (`'Mode.Auto'`), vectors (`X[i]`, `[i: 0 TO 2]`, `[ALL]`), conditional equations `{c: e; ELSE e}`, `_message`, `_printlog`, `_characteristic`, `Tools.*` and the system constants. The code is translated to C++ when the component is published or a plant is built; errors name the page and the line.
- **CTE data** – user connection types with forward and backward signals (complex connectors, `Port.T` in code), user enumeration types, parameter types text/characteristic/dimension/byte/enumeration, continuous and typed states, default visibility of connectors. Edit them from the Connection types and Enumeration types task cards.
- **Times & operating modes** – eight time slices, base cycle, operating mode, multi step number and backtracking in the Project manager; each object gets a time slice 1–8 and a sub-time slice A–H. The simulation load is shown as a circle in the lower right; an overload omits cycles (asynchronous) or slows the simulation (synchronous) instead of stopping it.
- **Snapshots and backtracks** – take a snapshot at any time (double-click Snapshots); it is saved in the project folder under `Snapshots/` with date and time as its name. Double-click a snapshot to load it and continue. Backtracks are listed under Snapshots while the simulation runs.
- **Coupling signal properties (2.15)** – per signal: default (preassignment), fixed value, scaling types 0–18 including the temperature ranges, limiting, unit; signal table import/export in the SIMIT text format from the shortcut menu of the station tables. Fixed values and limits can be changed while the coupling runs.
- **Forcing connected inputs** – an input can be forced even when it is connected (SIMIT signal splitter); releasing it reconnects the signal.
- **Scripts (chapter 6)** – Scripting > New script creates `Scripts/<name>.script`. The script editor starts, stops and checks scripts; all SIMIT instructions are supported (`INIT START STOP STEP GO GO-TO GO-FOR GO-UNTIL … TIMEOUT SAVE-IC LOAD-IC SIMTIME-RESET OPEN-LOG CLOSE-LOG PRINT PRINTF PLOT PLOT-CYCLE OPEN-PLOT CLOSE-PLOT FIX UNFIX RAMP IF/ELSE/ENDIF INCLUDE BREAK QUIT DIALOG`, `RANGECHECK`, `_Time`, `_t_*`, `_result`, `_ok`). DIALOG answers appear as buttons in the script editor toolbar.

## Engineering workspace

Both HydraPLANT and HydraDEV use the SIMIT window layout, so a SIMIT engineer finds every pane where they expect it:

| Area | Where | What it holds |
| --- | --- | --- |
| Menu and toolbar | Top | SIMIT menus (Project, Edit, Simulation, Window, Automatic modelling, Options, Help; HydraDEV: Component, Edit, Window, Options, Help) and the coloured icon toolbar. |
| Navigation | Left, collapsible from the vertical **Navigation** tab | HydraPLANT: Project manager, Couplings, Charts, Monitoring, Scripting, Lists, Snapshots, Find & replace, Consistency check. HydraDEV: the component type tree. |
| Editor | Centre | Open editors with title bar (minimize, maximize, close). Each open editor also has a tab in the bottom bar. |
| Properties / Diagnostics | Below the editor | Category list on the left (General, Input, Output, Parameter, State) and a grid on the right. Values are edited in the grid. Diagnostics lists the session messages. |
| Task cards | Right, tabs on the right edge | HydraPLANT: Components, Controls, Macros, Graphic, Templates, Projects, Signals. HydraDEV: the cards change with the page (Connection types, Enumeration types, Signals, Graphic, Controls, Components). |

Drag the dark splitters to resize the panes. Pane sizes are saved on normal exit.

### HydraPLANT pages

- **Portal** – start page: open or create a project, or open an example.
- **Project manager** – large icons for the project's charts, couplings and monitoring items, grouped as in SIMIT.
- **Charts** – open a chart by double-clicking it in the tree; each open chart gets a tab. **Window > Split horizontally / vertically** shows two editors side by side.
- **Couplings** – the VirtualPLC and PLCSIM couplings. The PLCSIM station page lists **Inputs** and **Outputs** in separate tables with SIMIT's columns (Default, Symbol name, Address, Data type, Device, Module, Comment, Scaling, Lower, Upper, Assigned to). Each table has its own filter.
- **Distribution and stations** – which station runs over which coupling.
- **Messages** – runtime messages with time, source and text.
- **Find & replace** – search object names, types, texts, parameters and coupling signals; double-click a result to open its chart. Replace renames object ids.
- **Consistency check** – runs the full plant check and lists unknown component types, coupling signals not assigned to a component, and inputs left at their constant default.
- **Properties of an object** – General (Name, Type, Time slice, Position, Size), Input and Output (Name, Value/signal, Unit, Source), Parameter (Name, Value, Unit, Origin), State. Assign a PLC signal by editing **Value/signal**; the list offers the existing tags and every station signal.
- **Simulation** – Initialize compiles and loads the plant; Start initializes first if needed, starts the couplings and switches to online values; Pause, Single step (F12), Multi step and Exit work as in SIMIT.
- **Task cards follow the editor** as in SIMIT: Macros/Templates/Projects with no editor open, Projects on Distribution, Signals on a station, Templates/Projects on the Project manager, all seven on a chart.
- **Signals card** – filter by source and name, origin, signal type and data type; Reset filter clears them.
- **Graphic card** – Text, Line, Rectangle, Ellipse, **Polyline**, **Polygon** and **Ellipse arc**. Choosing Polyline or Polygon starts drawing on the open chart: click points (Polygon: drag for a curve at a point), double-click or Enter to finish, Backspace or right-click to step back, Esc to cancel. The shape is stored with the object, so it can be moved and resized like any chart graphic.
- **Speed** – the toolbar list sets the simulation speed: 10 %, 25 %, 50 %, real time, 200 %, 500 %, 1000 % or as fast as possible.
- **Project > Archive / Retrieve** – Archive writes one `.zip` with the plant, its project component library and every User or Global component type it uses, so it opens on another computer. Retrieve unpacks such an archive into a new folder and opens it. Archives are ordinary zip files (stored, not compressed).
- **Project > Print chart (Ctrl+P)** – prints the visible chart scaled to the page, with its name as the heading.

### HydraDEV pages (component type editor)

The tree matches the SIMIT CTE: **General**, **Connectors**, **Parameter**, **Behavior** (States, Initialization, Cyclic calculation, Data record handler, Functions, Topology), **Visualization** (Basic symbol, Link, Operating window) and **Documentation** (German, English).

- **General** – Administration (Name, Version, Kind, Library family, Storage location, UID), Specifics (extendible component and connector, cycle multiple) and Change comments. Fields apply when you leave them.
- **Connectors** – Name, Connection type, Direction (IN/OUT), Number, Default, Unit. Click the `*` row to add a connector. Use the Delete / Up / Down icons above the grid. Extendible connector groups appear as one row. Double-click a type on the **Connection types** card to apply it to the selected row.
- **Parameter** – **Primary** and **Secondary** tabs; Name, Data type, Number, Default, Unit. Properties: Modifiable online, Minimum, Maximum, Enumeration labels, Secondary, Unit, Comment. Double-click an entry on the **Enumeration types** card to apply its labels.
- **States** – Name, State type (time-discrete), Data type, Number, Default, Unit.
- **Initialization / Cyclic calculation / Functions** – one C++ file split into sections with `//#section Functions`, `//#section Initialization`, `//#section Cyclic calculation` and `//#end`. Initialization and Cyclic calculation show only the body of `initialize(...)` and `calculate(...)`; Functions shows the helper region. The **Signals** card lists `in.`, `out.`, `par.` and `st.` names; double-click one to insert it. Older signal components without sections are split automatically when opened (an empty `initialize` is added) and saved that way on the next save. Renaming a component on the General page also renames its `component_<Name>` namespace in the code.
- **Basic symbol / Link / Operating window** – the symbol editor. The **Graphic** card picks a drawing tool; **Controls** adds an input/output field or connector anchors.
- **Drawing tools** (left column of the symbol editor):
  - **Pen / Bezier curve (P)** – click for corners, drag for curves.
  - **Polyline (Y)** – click straight points; Shift keeps 45° steps; double-click or Enter finishes; clicking the first point closes it.
  - **Polygon (O)** – click points; drag while placing a point to give it curve handles; double-click or Enter closes the shape.
  - **Ellipse arc (W)** – drag a box; the arc is the upper half of the ellipse.
  - Pencil, Line, Rectangle, Rounded rectangle, Ellipse, Regular polygon (G), Star, Text and Connectors as before.
- **Point tool (A)** – works like an SVG editor: drag a point, drag a curve handle (smooth points stay smooth, symmetric points stay symmetric, Alt moves one handle only), or drag a segment to bend it. Double-click an edge to add a point. The Properties panel shows the selected point's X/Y and **Corner / Smooth / Symmetric** buttons, plus **Close/Open** and **Straighten all** for the path.
- **Documentation** – German and English texts, saved as `doc de "…"` and `description "…"` in the `.hcomp` file.

Component definition directives: `comment <role> <name> "text"`, `secondary <name>...`, `changes "…"`, `doc de "…"`, `showname 0` (no name above the symbol), `state <name> <default> binary`, and named connection types such as `type output from float:NODE` (wired as float, shown as NODE). `quiet` lists inputs and outputs that appear on the symbol only once wired. Chart names may contain spaces (`chart "1 nAB"`), and choice labels may be any single word (`kg/h`, `%`). An optional `initialize(Inputs&, Outputs&, const Parameters&, State&, const hydra::Context&)` runs once when the simulation is initialized.

### Not supported yet (shown greyed out)

These SIMIT entries keep their place in menus and trees so the layout matches, but they are disabled:

- Automatic modelling: Analysis.
- Options: SU administration.
- Scripting, Lists and user macros (the "New …" entries in the tree).
- Floating or undocked panes.
- HydraDEV: Data record handler, Topology (page shows a note instead), password protection of component types.

HydraSIM uses its own name and a plain dark backdrop: no Siemens logos or SIMIT artwork are included.

## Wire two components

In HydraPLANT, use **Add object** to place a **Constant** and an **ADD** block. On the offline chart, click **Y** on the Constant, then **X1** on the ADD. A line follows the pointer after the first click. You can also start from the input, or click the visible signal name. Press **Esc** to cancel or use **Undo** to remove a completed edit. If several terminals occupy the same point, choose the intended one from the popup. Click compatible physical ports in the same way. For endpoints on separate charts, click the first pin, select the other offline chart tab, and click its pin. Each chart remembers its zoom and pan for the session. Right-click an object or chart tab (or press F2 when it has focus) to rename it. Connections and PLC tag references are preserved.

## Wire objects in a plant

Drag from one connector triangle to another, or click the first and then the second. While a wire is open, the connectors that accept it are ringed. Releasing or clicking on a component picks its free connector (or lists them). Clicking empty chart places a corner; right-click or Backspace removes the last corner and Esc cancels. Charts open at 100%.

## Draw component symbols

In HydraDEV open **Basic symbol**, **Link symbol** or **Operating window**. The grid is square, in chart units, and starts at 100%.

- Tools are on the left. The top bar has undo, copy, paste, duplicate, group, rotate, flip, order, zoom, snap and colours (Shift+click a colour for the outline).
- **Layers** lists every shape, front first, with groups. Click to select, click the dot to hide, double-click to rename, drag to reorder.
- **Properties** edits the selection in place: position, size, rotation, colours, corner roundness, polygon sides. With nothing selected it edits the component: size, **Grow per connector** (height follows the input count), variable counts, connector types and connector lines.
- **Connectors** tool: drag one triangle, or drag the ends of an orange line to spread a whole side along it.

## Connectors in behaviour code

A signal component can declare a variable number of connectors and the data type each accepts:

```
variadic input X 2 2 16      # base name, default, fewest, most
type input X bool            # bool, int32, float; inputs may list several
size 70 46 16                # width, smallest height, height per connector
```

In `calculate`, loop over `ctx.pins` or ask for one by name:

```cpp
const auto c = ctx.pin("X3");
if (c.exists && c.connected) {
    if (c.type == hydra::type::real) out.Y = c.value;
    else if (c.type == hydra::type::int32) out.Y = static_cast<int>(c.value);
}
```

`exists` means the object was configured with that connector, `connected` means a wire or PLC tag is attached, and `type` is the type of whatever drives it. `ctx.outputPin(name)` does the same for outputs. An undeclared output counts as float; an undeclared input accepts anything. Components that use these directives need this version or later.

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

## Pipes and line variables

A **Pipe** is a line with an inlet (A), an outlet (B) and its own Length, Diameter, Inclination and loss parameters. Wire a valve outlet to the pipe inlet and the pipe outlet to a tank inlet directly. Two tanks or hubs still need a pipe, valve or other branch between them.

**Couplings > Import hardware export...** reads the XML written by Siemens' HWCNExport tool. Each PLC station appears under Couplings with its CPU, IP settings and a filterable signal table (symbol, address, data type, direction, device, module, comment). Importing a station again replaces it. Only I, Q and M signals are listed; blocks, timers and counters are left out. The signals are not yet exchanged with a PLC.

Every line carries `Pressure`, `Temperature`, `Flow`, `MassFlow` and `Density`. Declare more with **Line variables...** (for example `Concentration`, or a labelled `Liquid` with `Water Oil Glycol`). *Average by flow* mixes like temperature; *keep the largest inflow* is for labels. Pressure boundaries and tanks have a `Line: Name` property for the value they supply or start with.

**Sensors.** Set *Sensor taps* (0 to 8) on a pipe. Wire a tap to any signal input and choose the variable it reads. Tanks have a `Contents` tap. A behaviour can take the whole line instead (`type input Line line`):

```cpp
const auto line = ctx.pin("Line");
double c = line.field("Concentration");
double t = line.field("Temperature");
```

A branch component can change a variable passing through it by defining `lineLaw(par, state, ctx, flow, name)`, in the same way as `thermalLaw`. A liquid label does not change the hydraulic density or viscosity; those are set for the whole plant.

Properties are grouped in **General, Input, Output, Parameter** and **State** tabs and edited in place: click a value, type or pick, then press Enter or click elsewhere (Esc cancels). No dialog opens. Double-clicking an object shows its Parameter tab. Offline values are stored in the plant; in Simulation view, parameters marked tunable are written to the running model.

Pins on the chart have no labels; point at one to see its name in the status bar. Every present pin is drawn, wired or not, and components grow so that pins do not overlap. Counted pins (inputs, outputs, sensor taps) follow their count. Optional readings such as a pipe's `Velocity` are switched on per object with the **Pin:** rows in its properties.

`Examples/PipeLines.hplant` shows all of this.

## Typed connectors, editing connectors and sizes

- A connector declared `bool` or `int32` is a real `bool` or `std::int32_t` in `Inputs` and `Outputs`.
- On the Basic symbol, the Properties panel adds, renames and removes connectors. Update the behaviour code after renaming.
- **Size follows** ties the width or height to a parameter or connector count (`bind width Length 10 40`).
- Plants saved with the old 100 x 65 size take the component's size when opened.

## Classic PLCSIM (S7-300/400) and word/double word signals

HydraPLANT exchanges values with S7-PLCSIM V5.x through Siemens' S7ProSim interface. S7ProSim is 32-bit, so the solution builds a small helper, `HydraS7Bridge.exe`, next to HydraPLANT.

1. Import the hardware export, open the station and select signals. **Add to PLC tags** creates one tag per signal at its PLC address. Tick **Join word pairs as DWORD** to turn two neighbouring words into one double word. An analog range (value at 0 and at 27648) is optional.
2. Drag the tags from the Signals card onto a chart, compile and load online.
3. Start PLCSIM, download the PLC program, set RUN-P, then press **Connect PLCSIM** on the station page and start the simulation.

Words and double words are passed bit for bit. A component declares them with `type input Command dword` / `type output Status dword`; `Examples/DriveDW.hplant` shows a drive that receives a command double word and returns a status double word.

Limits: inputs and outputs only (no memory or data block access); tested against a stand-in for S7ProSim, not against real PLCSIM. PLCSIM Advanced (S7-1500) is not connected yet.

## Editing without pop-up windows

Tables are edited in place: click a cell in the PLC tags, component variables, component definition or property tables. Other input and confirmations appear as a table docked at the bottom of the window. Separate windows remain only for component operating windows (faceplates) and the Windows file open/save pickers.
