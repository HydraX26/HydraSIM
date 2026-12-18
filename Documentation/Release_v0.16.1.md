# HydraSIM v0.16.1 — Drawing tools and SIMIT gaps closed

Build identity: `P161-SIMIT-02`. Baseline: v0.16.0.

## Drawing
- Symbol editor (HydraDEV): new **Polyline**, **Polygon** (click points, drag for curves) and **Ellipse arc** tools. The Graphic card's Polyline, Polygon, Ellipse arc and Bezier curve entries pick them.
- Point tool works like an SVG editor: bend a segment by dragging it; smooth and symmetric points keep their shape while a handle is dragged (Alt: one handle); per-point Corner / Smooth / Symmetric buttons, point X/Y, Close/Open path and Straighten all in Properties.
- Charts (HydraPLANT): new graphic types GraphicPolyline, GraphicPolygon and GraphicArc. Polyline and Polygon are drawn point by point on the chart; the path is stored with the object (`appearance` caption, now up to 4000 bytes).

## Previously greyed out, now working
- Simulation speed factor: 10 % to 1000 % and as fast as possible.
- Project > Archive / Retrieve as a self-contained zip (plant, project library, used User/Global types).
- Project > Print chart (Ctrl+P).

## Fixes
- Menu bar uses the SIMIT chrome colour; menu items without an icon no longer show a black square.
- HydraDEV Open uses the CTE tree; older behaviour files are split into sections on open; renaming a component renames its code namespace.
- Windows acceptance tests updated for the SIMIT layout: hidden toolbar buttons are invoked as commands, task cards are selected through the shell, and the Couplings tree skips the "New coupling" entry.

## Verification
- Portable tests: 35 of 35 pass, including five new archive checks (CRC, round trip, retrieve, no overwrite, unsafe paths).
- Built with MinGW and checked under Wine. Not yet built with MSVC or run on Windows.
