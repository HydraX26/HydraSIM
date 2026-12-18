# HydraSIM v0.16.0 — SIMIT layout parity

Build identity: `P160-SIMIT-01`. Baseline: v0.15.4.

## What changed

- HydraPLANT and HydraDEV use the SIMIT window layout: toolbar, collapsible navigation on the left, editor with title bar, Properties/Diagnostics pane under the editor, task cards with vertical tabs on the right, editor tabs in the bottom bar. Colours and the Tahoma font follow SIMIT; menus are owner-drawn in the same style.
- HydraPLANT: SIMIT menus; project tree (Project manager, Couplings, Charts, Monitoring, Scripting, Lists, Snapshots, Find & replace, Consistency check); Project manager tiles; Distribution, Messages, Find & replace and Consistency check pages; PLCSIM station page with separate Inputs and Outputs tables; SIMIT property categories (General, Input, Output, Parameter, State) with signal assignment in the grid; Signals card filters; Templates and Projects cards; Initialize / Start / Single step / Multi step / Exit.
- HydraDEV: the CTE tree and pages — General form, Connectors, Parameter (Primary / Secondary), States, Initialization, Cyclic calculation, Functions, Basic symbol, Link, Operating window, German and English documentation — and the page-dependent cards (Connection types, Enumeration types, Signals, Graphic, Controls, Components).
- Component model: `comment`, `secondary`, `changes` and `doc de` directives; optional `initialize(...)` called once at simulation start; behaviour code sections (`//#section …`, `//#end`).
- New macro library: Random, Sawtooth, Sine, Square, Triangle.

## Not supported yet (greyed out)

Archive, Retrieve, Print, Analysis, SU administration, Scripting, Lists, user macros, speed factors other than real time, undocking panes, Data record handler, Topology, component password protection.

## Verification

- Portable tests (Linux, g++): 35 of 35 pass.
- Windows desktop acceptance (`Tests/DesktopTests.cpp`): the HydraDEV page helper and the component-authoring test were updated for the CTE tree; the HydraPLANT tests that click removed buttons or old task tabs still need updating and a run on Windows.
