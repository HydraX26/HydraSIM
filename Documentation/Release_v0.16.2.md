# HydraSIM v0.16.2 — Screen-by-screen SIMIT comparison

Build identity: `P162-SIMIT-03`. Baseline: v0.16.1.

A real SIMIT project (chart, PLCSIM Advanced station, a user component type) was rebuilt in HydraSIM and every screen of it compared with SIMIT. These changes came out of that comparison.

## Model and file format
- Chart names may contain spaces and start with a digit (`chart "1 nAB"`, `place Obj "1 nAB"`). Names with spaces are written in quotes.
- Choice labels may be any single word, e.g. `choices UoM C barg % kg/h`.
- Named connection types: `type output from float:NODE` wires like `float` and is shown as `NODE` (SIMIT user connection types; their member signals are not supported yet).
- Binary states: `state Name 0 binary` (shown as binary / True / False).
- `quiet` now also hides inputs; a quiet connector appears on the symbol only when a wire uses it (a PLC assignment no longer makes it visible).
- `showname 0` in a component definition hides the object name above the symbol (SIMIT: Show name).

## HydraPLANT
- Task cards follow the active editor as in SIMIT: no editor → Macros, Templates, Projects; Distribution → Projects; station → Signals; Project manager → Templates, Projects; chart → all seven.
- Default pane widths as in SIMIT. An empty Main chart and an unused VirtualPLC coupling are hidden; S7-1500 stations appear under "PLCSIM Advanced"; station editor title "PLC1 (PLCSIM Advanced)".
- Distribution properties: Localhost (Host address, Communication interface) or the selected instance (Name, Simatic project name, Simatic station name, Simatic project path, Instance number (VC), Managed by HydraSIM, Instance name).
- Chart: object names centred above symbols in SIMIT blue, thin black signal lines, offline output values shown as `#.##`, PLC assignments kept in Properties. A chart's properties show only General with "Name".
- Object properties: General rows in SIMIT order (Name, Time slice, Position, Width, Height, then Type and optional pins). Property categories respond as soon as an object is selected.
- Edit > Cut/Copy/Paste and Window > Close all are greyed without an open editor.
- `HydraPLANT.exe <project>.hplant` opens a project from the command line.
- Graphic polyline / arc styles are Blue and Black, 1 px.

## HydraDEV
- General page: Components, Enumeration types and Connection types cards; the Properties pane is collapsed on General and documentation pages.
- Window > Close all works.
- Symbol editor zoom steps through presets (25 … 100, 150, 200, 300 … 1200 %) from the toolbar and the + / − keys.

## Verification
- Portable tests: 35 of 35 pass.
- `HydraSIM_vs_SIMIT_comparison.pdf`: all 45 SIMIT screenshots side by side with the same HydraSIM screen.
