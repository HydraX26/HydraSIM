# HYD-SPEC-011 — Classic workspace implementation, revision 0.6.0

## Scope and design reference

This version implements a familiar industrial engineering workspace as requested, rather than the previously scheduled PLC adapter milestone. Reference: Siemens SIMIT V11.2 operating manual, 04/2024, sections 1.5 and 1.7 (https://cache.industry.siemens.com/dl/files/664/109963664/att_1277056/v1/SIMIT_enUS_en-US.pdf#page=24). Layout and workflow conventions were used as the reference; all HydraSIM graphics and implementation are original. No Siemens product branding, icon files, code, or assets are included.

## HydraPLANT

- Top menu/shortcut bars with project, engineering, chart, simulation and trace actions.
- Offline and online are independent views. Offline is the default. **Compare** displays both at once. The active runtime continues executing while editing offline. The chart tabs and left tree in online mode come from the deployed revision, not the current engineering draft.
- Blue engineering header and amber online header. The online mode bar also has an amber tint. These are original HydraSIM colours centralized in the UI renderer.
- Left tree with original project/folder/chart icons; offline and deployed chart hierarchies. Choose a chart to activate the appropriate view. A new project starts with an empty Main chart. There is no fabricated online chart before deployment.
- Right task cards: Components (search and drag/drop), Signals (offline defaults or online values based on the selected view/object), Project (chart/object/library counts and runtime statistics).
- Property inspector beneath the chart. Double-click editable rows. Offline properties and online tunable fields use the existing validation layer. Named insertion, explicit port count changes and index-based tuning are accessible via Engineering menu dialogs.
- Resizable left/right panels and bottom trace pane. Toolbar actions for Undo, Redo, New Chart and Fit. Dragging an object previews its outline; the offline model is committed only on release.
- Compile and Load online remain separate commands. Load is disabled until a prepared build is available. Start/Pause/Step/Reset are enabled when a runtime is loaded. Closing, resetting and activation preserve previous runtime policies.

## HydraDEV

The left page selector opens General/Dimensions, Variables/Connectors, C++ behaviour, Basic symbol, Link symbol, Operating window and Raw component definition. Each page has a focused editor and contextual authoring actions on the right. General settings are presented in a two-column table; double-click to open the existing validated properties dialog. The variable table still uses the validated editing dialog. The raw editor is available as a separate advanced page. Native source editing uses the Windows EDIT control, not a full Visual Studio code editor. Embedded Direct2D vector previews use the component's declared defaults; modal previews still permit alternative dimensions or online tuning. Visual primitives, anchors and dynamic bindings are unchanged at the SDK/serialization level.

## Direct2D design

`Shared/NativeChrome.hpp` owns Direct2D/DirectWrite drawing resources for custom controls, headings and previews. Each HydraPLANT chart owns its `ID2D1HwndRenderTarget`, resized to the chart client area and recreated after draw/device loss. Windows chooses available hardware/software acceleration. The existing chart GDI fallback is retained. The shell uses the Direct2D DC renderer for Win32 paint integration, including the original toolbar iconography. System menus, editable tables, trees, tabs, edit controls and accessibility/keyboard behaviour use native Win32 common controls. The layout and palette are separated from runtime code in `WorkspaceLayout.hpp` and `NativeChrome.hpp` respectively. This is not a pure all-custom DirectX GUI and does not guarantee hardware acceleration on every PC. No Direct3D renderer or additional dependency is introduced.

## Trace

Both apps show the same virtual list (Win32 LVS_OWNERDATA) with Time, Severity, Source, Message. Warning/error text has distinct colours. Double-click a message for its full contents. Filter, Find, Pause view, Export, Clear and Open log are real actions. Pause freezes the view, not logging. Only the latest 5,000 matching entries are displayed; export and persistent logging are not constrained by this display cap (subject to the existing trace retention policy). When a selected trace entry remains present after refresh, selection is restored using its sequence number. Trace updates are driven by the existing revision counter, not by inserting every row every timer tick. No runtime logging categories are removed.

## Windows acceptance checklist

1. Extract into a fresh folder and run `build.cmd` from PowerShell. All three native projects must build and the Windows native smoke test must pass. Preserve `.hydra/logs/solution-Release.log` if not.
2. Launch HydraPLANT. Confirm blue default Offline mode, Main chart, empty Components task card, four-column Trace and proper toolbar/menus. Resize and maximize. Drag both side dividers and bottom trace divider; test 100% and high-DPI Windows settings (current layout uses physical pixels, not full per-monitor DPI scaling).
3. Create two empty charts using the New Chart action. Switch tabs, use Undo/Redo, fit, zoom and pan. Switch to Online before a load; it must show no active runtime and no deployed chart tabs.
4. Compile the empty plant, wait for prepared build, load it online and start. Verify independent chart navigation, amber Online view, Compare and live cycle/time indicators. Create another offline chart while running; verify the online tree and tabs do not change until the prepared revision is loaded. Pause, step and reset. The build smoke test exercises the underlying deployment but not the UI interaction.
5. Test the Components, Signals and Project task cards. With no user-defined components, the first two are intentionally empty. Test named insertion or variable edits only after creating your own components; none ship with HydraSIM.
6. Launch HydraDEV. Navigate all seven pages. The General table should show an undefined component, variable list should be empty, and graphical pages should show the prompt to define properties. Confirm raw and C++ source pages retain edits while changing pages. Use a user-authored component later to verify symbol rendering, connector anchors, variable binding and operating-window tuning; no test component is installed.
7. On both apps, trigger an error via invalid input or a compile attempt, confirm warning/error colouring and message detail, use Find/severity filters, pause and resume, export and open the persistent log. Verify Clear changes the view without erasing the persistent file.
8. Check Direct2D/DirectWrite in the trace and inspect rendering during window resize and minimize/restore. Fallback behaviour may be exercised on a machine without suitable graphics support. Check keyboard navigation/focus through native controls.

## Verification and limitations

Portable GCC C++20 core tests and native Linux shared-module compile/load tests passed; the portable workspace layout test covers multiple resolutions, both apps, trace sizes and view selection/split geometry. This environment cannot build against the Windows SDK or launch MSVC/Win32 GUI applications, so no Windows screenshot or visual acceptance claim is made. Full docking, detached editors, per-monitor DPI scaling, icon-only configurable ribbons, advanced freehand graphical editing, PLC adapters, trends and other roadmap items remain pending. The existing component and plant formats, SDK ABI, native code generator, solver and runtime logic were preserved from v0.5.1. Libraries contain no components. Apache 2.0 is retained as provisional licensing.
