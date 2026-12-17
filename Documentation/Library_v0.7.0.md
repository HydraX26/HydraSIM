# HydraSIM v0.7.0 — first editable standard library

The library is original HydraSIM C++ and vector metadata, inspired by conventional process symbols and the user-provided Siemens CHEMBASIC application example (07/2025, pp. 8–14, 19–23) and operating manual (07/2026, sections 1.3, 1.4 and 1.5). No Siemens source, images, project archives, licensed files or manuals are redistributed. These are independently implemented engineering approximations, not a compatible replacement for the Siemens library or its proprietary file formats.

## Start from the application

- Build from Windows PowerShell with `./build.cmd` (native MSBuild, not dotnet). The solution runs its core tests and compiles/deploys the supplied example plants automatically. Launch `bin/x64/Release/HydraPLANT.exe`.
- File > Open liquid process example, then Compile, Load online, Online, Start. The example is an isolated single-liquid training model with an actuator-controlled inlet valve, tank, outlet valve, pressure terminals, connector hubs and measurement signals. At 4 s the inlet valve should reach 55%. The trace records compilation, deployment and calculation failures. Use Chart > Fit both charts if needed.
- Select an online object, then Visualization > Open selected online operating window (or double-click the object). Click the mode control to choose a labelled dropdown. Tune the drive's ManualPosition or the valves' manual positions. Structural changes are offline and require Compile / Load online.
- Open HydraDEV. File > Edit library component, choose a type. All source and graphics are editable. File > Duplicate library component creates a new draft and renames the generated namespace. File > New component wizard generates a native C++ template. Engineering > Component information displays model limitations and units. Engineering > Test component defaults builds a small native DLL and calls its default refresh and 10 ms smoke step with a synthetic medium/pressure fixture. This is not a full component validation test. Publish compiles before replacing a type and archives the previous version.

## Library types

| Group | Types |
|---|---|
| Hydraulics | Pipe, Connector, PressureBoundary, Tank, Valve, Pump, Nozzle |
| Measurements | PipeMeasure, FlowIndicator, PressureIndicator, TemperatureIndicator, LevelIndicator, WeightIndicator |
| Actuators | AnalogDrive |
| AnalogBasic | ADD, SUB, MUL, DIV |
| AnalogExtended | Integrator, Limiter, MinMax |
| BinaryBasic | AND, OR, NOT, XOR |
| Standard | Constant |
| Timing | TON |

27 types. Each is a dedicated editable directory with a `.hcomp` definition and `Behaviour.hpp` source. The build does not depend on third-party libraries, Python, .NET or a Siemens installation. HydraPLANT discovers the source definitions immediately and compiles the chosen components into the actual plant module. HydraDEV's published probe DLL is for compile/default testing, not the plant runtime.

## Numerical conventions

- SI quantities: absolute Pa, m3/s signed from A to B, kg/s, m, kg, seconds, K. Kvs/Kv0 use m3/h at 1 bar for water. Speed and stroke use percent. User-facing units are annotations, not automatic conversions; all signals are numeric doubles.
- All branches remain two-port and nodes have a shared pressure. A branch can only be connected to a node; add a Connector between two branches. A tank's ports are at common bottom pressure. Positive flowIntoObject at a node increases inventory.
- Pipe: laminar Poiseuille resistance + approximate fixed Darcy friction factor and minor-loss quadratic term; this smooth composite is not an exact laminar/turbulent regime switch. Pump: signed monotonic quadratic pressure-flow model with pressure rise proportional to squared speed; no cavitation or check valve. Valve: linear, square-law, equal-percentage opening; small leakage at zero prevents common floating-island problems. No graph-based arbitrary characteristic curve in this release. Nozzle: Kvs restriction. PipeMeasure: finite, small pressure loss, constant configured medium temperature.
- Tank: fixed area, volume integrates flow, level and mass derived; rejects a dry/overflow step and leaves accepted state intact. No overflow or separate nozzle elevations, gas padding or pressure-dependent gas volume. No enthalpy/heat transport, water/steam properties, reactions, mixtures, gas or multi-medium networks. Temperature indicators only report a connected signal, not independently computed thermal behaviour.
- `Context::input(name, fallback)` reads a declared physical input. The code generator captures all physical commands before the hydraulic solve from the previous accepted outputs, including signal-to-physical feedback. Physical outputs update before the signal scheduler. Signal-to-signal dependencies retain topological order; signal-only algebraic loops are rejected. Default refresh can propagate signal outputs for the next physical evaluation; it does not advance time. Multi-rate scheduling remains available only for signal blocks.
- The cold-start secant-linearized network estimate avoids starting all unknown node pressures at zero, improving convergence in networks combining quadratic resistances with near-ideal measuring branches. The nonlinear residual checks still govern acceptance; an unsuccessful solve rolls back state. Prototype limits remain 128 nodes and 1,000 objects.

## New metadata

```
param Mode 0 0 1 1
choices Mode Manual Automatic
param Pressure 101325 0 1e9 1
unit param Pressure "Pa"
description "Editable component documentation."
```

Choice labels are identifiers, values are consecutive integral indices starting at zero. The normal engineering and tuning dialogs use non-editable selection lists; the advanced raw metadata/source editor remains text by design. Values with invalid enum indices are rejected by both engineering validation and generated runtime setters. Descriptions and units are editable from HydraDEV. The additional `lineup` graphical primitive draws a rising diagonal in normalized bounds. Symbols and operating windows remain declarative and fully editable. `Test component defaults` is an explicit action, not a guarantee of correct component physics.

## Verification

Portable GCC C++20 core tests passed. All 27 shipped types were included in one generated native shared module. Three example modules compiled and ran for 200 steps each. The process example reached 55% valve opening after four seconds, level approximately 0.999428 m and meter mass flow approximately 0.520836 kg/s. The tests compared integrated net flow to tank inventory, indicator output to physical signal, and tested invalid enum rejection, valve closure and failed-step rollback. All 27 independent default probe DLL-equivalent modules compiled and executed successfully under Linux. No Windows/MSVC/Direct2D execution was available here. The included build.cmd repeats the core and generated plant tests under the installed Visual Studio toolchain; the GUI must be acceptance-tested on Windows.
