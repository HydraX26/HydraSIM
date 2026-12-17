# HydraSIM v0.15.3 — Chart controls and graphics

Build identity: `P153-PALETTES-04`. Baseline: v0.15.2. Manual reference: SIMIT V2607, sections 3.2 and 3.3, especially pp. 219–222 and 248–251. These are original native HydraSIM implementations, not Siemens product assets.

## Engineering workflow
- Open **Open controls and graphics example** from the HydraPLANT startup portal. Compile, Load online, and select Simulation. The example is `Examples/ControlsAndGraphics.hplant`.
- In Project view, choose the Controls or Graphic task card. Search or expand the category, then drag a leaf onto the chart (or double-click it to insert). Move the object normally. Wire control outputs to inputs using the existing pin gestures.
- Display controls: Binary display, Analog display, Digital display, Bar graph display. Input controls: Button (timed pulse), Switch, Step switch, Digital input, Slider. Their original metadata, graphics and C++ source are editable in HydraDEV.
- Online: double-click Switch or Step switch to change its discrete value; double-click Button to start a timed pulse. Click along the slider track to change its position; double-click opens its operating window. Digital input is edited in its operating window. The pulse uses simulation time, not wall-clock time, and remains active while paused until stepping advances time. Existing ownership and runtime validation apply.
- Graphic elements: Text, Line, Rectangle, Ellipse. Use offline Properties to set dimensions (10–2000 chart units), text (up to 240 bytes), and the available style choice. Placement, moving, undo/redo and template copy are supported. These objects use editable zero-port component definitions, not a separate drawing engine.

## Model and implementation
`Shared/TaskPalette.hpp` supplies palette identities, labels and direct control actions. `Shared/App.cpp` supplies tree selection, insertion, property editing, native chart interaction and Direct2D/GDI drawing. `Model.hpp`/`Model.cpp` add optional per-instance width, height and caption with an `appearance` record. Earlier plant files without this record remain readable; older binaries cannot necessarily read new files. No native ABI change. The original 29 library types are unchanged; 13 palette types bring the total to 42. There are six example plants. No new physical equipment, dependencies, executable projects or communication adapters.

## Actual evidence
Final portable run: **31/31 stages**, **370 distinct assertion locations and labels**, 50.31 seconds total recorded stage time. The native controls example produced Slider.Y=150, Analog.Fraction=0.75, Bar.Fraction=0.75 and Digital.Value=-23.75. Tests also cover switch/lamp propagation, step switch range checks, pulse expiry/retrigger, invalid enumeration rejection, appearance serialization, undo and template copying. The standard/project-local variants remain 14 and 16. The deliberately disconnected ADD module produced 7 instead of 14 and the ordinary verifier correctly rejected it. The complete raw results, assertion TSVs and report are included in TestResults.

Windows/MSVC build and desktop acceptance have NOT been executed. The Windows test source checks native palette tree insertion and startup example access. It does not yet verify all mouse gestures and visual outcomes of online controls.

## Outstanding parity
- PAR-07-09: partial. Image button/switch/step switch, isolator/action, richer control styling and full UI acceptance remain missing. Slider is click-to-set rather than a continuous drag gesture. Input controls are existing signal components with runtime parameters, not a dedicated SIMIT control engine.
- PAR-07-10: partial. Polyline, arc, Bezier, image insertion, handle-based drawing/resizing, z-order editing and general animation bindings remain pending. Static elements currently consume model object slots and are rendered as component symbols. Their style choices are intentionally limited.
- Full editor docking, standalone PLC connector objects, multiple virtual PLC stations, PLCSIM Advanced and other pending items in the parity audit are unchanged.
