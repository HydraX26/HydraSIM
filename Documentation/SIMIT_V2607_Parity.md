# HydraSIM platform parity register — through v0.14.2

**Primary reference:** Siemens, *SIMIT Simulation Platform (V2607), Operating Manual*, July 2026, document A5E56259345-AA, supplied as `SIMIT_enUS_en-US.pdf`, 384 pages. The accompanying `SIMIT_V2607_Section_Index.tsv` is extracted from the reference PDF bookmarks. Page numbers are PDF/printed page numbers. Keep the original manual in the private engineering reference set; do not copy Siemens graphics, code, logos or proprietary file formats into the public product.

## Product decisions

- Reproduce the engineering workflows and functional behavior in the manual using original native C++ implementation and original graphics. The manual supersedes earlier UI sketches where they disagree. Preserve deliberate HydraSIM deviations: editable supplied libraries, no license locks, explicit native compile/load, and offline/online state isolation. No physical hardware, actual plant connection, physical PLC, fieldbus interface or SIMIT Unit. Existing hydraulic/thermal components remain supported; new physical models are outside this UI release. Virtual controller integration is in scope, but no claim of Siemens emulator compatibility without a real supported adapter and test.
- Keep HydraPLANT, HydraDEV, HydraTrace and the embedded Testing menu. No new application project, no permanent trends on the plant workspace. Maximized startup, native Direct2D/DirectWrite, typed selection lists, in-app assistance, and original source for all standard types.
- An implementation passes only when an ordinary user can execute the workflow through the real application and observe its effect. Portable tests are useful for calculation/persistence/network behavior, not evidence for Windows rendering or desktop interaction. Do not equate an entry in the index with a feature being implemented.

## P0: project navigation, couplings and task cards (this revision)

| Reference | v0.13 implementation | Remaining work / acceptance |
|---|---|---|
| 1.5 pp.28–30, 8.1.1–5 pp.351–354 | Project tree now exposes settings, Couplings, Charts/New chart, Monitoring and snapshot actions. Double-click and context actions open actual handlers. | Separate Project/Simulation tabs, project manager, portal landing page, editor tabs, detachable editor windows; full keyboard navigation. |
| 2.2 pp.64–66, 2.13.1 pp.171–180 | Dedicated central coupling editor, PLC-perspective Input/Output groups, symbolic names, register addresses, type dropdown, explicit model field, filtered table, add/edit/delete/settings/import/apply/listen/stop. | Separate configurable station objects, tag declarations before binding, typed signal bus, comments/defaults/units, bulk selection, column filters/sort, scaling/limits, readback, actual data quality. |
| 2.13.2 pp.181–190 | Legacy `.hcpl` import; native project file retains named tags and port. | Native named-tag CSV import/export, STEP 7/TIA lists, hardware export XML, mappings and preview/validation. Do not claim SIMIT file compatibility. |
| 2.13.3 pp.191–194, 3.3.7 p.255 | Offline Signals card includes configured PLC symbols. | Drag tags into charts, dedicated I/O connector objects, shift drag and controls, implicit bindings independent of transport. |
| 3.3.1 pp.246–248, 3.2.3.1 p.223 | Expandable library category groups, component icons, searchable catalog and actual Direct2D symbol preview; basic nonphysical blocks use white/outline styling. | Separate Basic/User/Global/Project library roots, project packaging and management, hierarchical folders, preview with description/UID/tag count, open in HydraDEV, full standard block catalog. |
| 3.2 pp.216–245 | Existing chart interactions and context actions retained. | Multi-selection, alignment, true routed segments and route handles, standalone controls and graphics, chart activation, print. |

## Next implementation batches (not delivered in v0.13)

**P0 — Coupling architecture and engineering visibility.** 2.1, 2.3–2.7, 2.13: decouple tag declaration from model binding; persistent multiple couplings and stations; activation/deactivation; PLC-perspective typed I/Q process image and optional DB access; per-station time slice; CSV/XML import with preview and errors; explicit adapter capability detection; PLCSIM Advanced via the installed supported native SDK and licensed local virtual instance, with no fabricated emulation. No real PLC or real plant connection. First validate a real test signal exchange and adapter lifecycle. The Modbus TCP backend in this revision is loopback-only, one client, one project coupling, max 256 bound tags, REAL32/UINT16. It is not a Siemens CPU emulator or a PLCSIM adapter.

**P0 — Workspace and library.** 1.3, 1.5, 3.1–3.3, 8.1–8.2: project view/portal, compact toolbar and context-first commands, editable tree and proper open editor tabs, true docking, property group tabs and user/project libraries. Add controls and graphics as first-class chart objects, with original IEC-style symbols, real bindable data and validation. HydraDEV retains editable C++ rather than proprietary CTE language. Extend metadata-aware completion and syntax colors to semantic diagnostics, signature help, undo, line numbers and source navigation. Use §8.2.18–20 for enumeration, component management and connection type workflows; this manual does not replace the dedicated CTE reference.

**P1 — Runtime operator experience.** 1.7: preserve independent compiled offline/online revisions; implement explicit initialize/exit, multi-step, simulation speed, load display and project time-slice editor; synchronous/isochronous modes only when adapter supports them. Existing pause/start/step/reset and warm deployment remain. No claimed distributed or deterministic real-time equivalence. 1.8: evaluate isolated virtual distributed execution later.

**P1 — Coupling adapters.** 2.8–2.12: add local/isolated OPC UA client/server and shared-memory/table reader with explicit protocol/SDK tests. OPC DA, PLCSIM classic, MCD, Plant Simulation and gPROMS require separate feasibility and vendor integration decisions; do not provide fake adapters. 2.14: software device-fault simulation without actual fieldbus hardware.

**P1 — Engineering composition and automation.** 3.4 and chapter 4: reusable macro definitions and exposed ports, parameter definitions, project/folder activation, search/replace, template substitutions, table/IEA/CMT import where source formats are documented and test fixtures available, bulk engineering and atomic validation. Existing chart-copy templates are not true macros. 3.5: migrate HydraSIM formats; importing proprietary SIMIT projects is a separate interoperability effort and not assumed.

**P1 — Monitoring and diagnostics.** Chapter 5: HydraTrace as separate executable, multi-channel trends, message classes and acknowledgement/archive, trend editor, search and replace, consistency check results with jump to source, analysis and dependency reports. Implement snapshot persistence/backtrack and cross-revision protection; preserve current in-memory snapshots. 8.2.1/3/12/13: load, backtrack, characteristic and search dialog workflows.

**P2 — Automation.** Chapter 6: native scenario/script runner with simulation commands, waits/time slices, conditions, snapshot operations, signal forcing, log and trend export, bounded execution, cancellation, typed data, trace. Prefer a native declarative scenario language or compiled C++ tooling rather than introducing a managed scripting runtime. Validate against real model values.

**Excluded/intentional deviation:** licensing/dongle/DEMO restrictions (1.2/chapter 7), physical interfaces, real plant connection, Siemens-proprietary CPU execution and internal formats without a documented/licensed independent path. Open-source editable standard components override the protected Basic components convention. System hardening is reviewed for isolated test environments; no firewall/IP changes are automated.

## Windows acceptance for this revision

1. Build the actual solution using `build.cmd`; ensure three applications only. Launch HydraPLANT maximized, with no trend pane embedded. Run existing Testing menu cases using real windows.
2. New plant: project tree must show Couplings → VirtualPLC (Modbus TCP). Double-click and observe central tag editor, not a modal list. Add an ADD component, reopen coupling editor, add command and feedback tags without compiling. Edit symbol and address; confirm dropdowns cannot accept free-form encoding/direction. Reject duplicate names, overlapping registers and chart-driven inputs. Cancel a dialog and confirm no project mutation.
3. Save project; close/reopen; check tags, coupling name and TCP port retained. Undo/redo tag changes and confirm filtered list is refreshed. Right-click a tag and edit/delete the selected filtered row (not a different row). Switch chart selection and return to coupling editor; verify hidden raw editor is unaffected.
4. Open supplied VirtualPLC example: seven tags visible. Compile and Load online, confirm runtime paused. Apply tags, use existing PLC task card Test write to send 3.5 and 4.5 to Sum.X1 and X2, Step, read Sum.Y = 8. Listen on local port, verify actual loopback TCP (existing native tests perform this), stop listener. Change offline tag address while online revision is active; confirm Apply/Listen reject mismatch until a new revision is compiled/loaded. Existing online values must be unaffected by draft edits.
5. Components task card: collapse/expand groups, filter by name/category, select a type and compare preview with chart symbol, double-click and drag/drop to chart, verify real pin wiring. No hidden or duplicate items. At 100/150/200% DPI, resize and check toolbar/table labels remain readable; test context menus by mouse and keyboard.
6. Existing Windows GUI test suite must remain intact; this release's new UI workflows require additional actual desktop acceptance. Portable evidence is in `TestResults/v0.13-portable/` and does not constitute a Windows GUI pass.

Reference SHA-256: `a55b209c1e9cc671da2726646db78be5caa136105f5972173361c02dd3eeb6c9`

## v0.14.0 implementation delta

- 3.1 pp.211–212: initial project-manager central grouped editor with navigable entries and consistency check. Full project manager editing, drag/drop, versioning and time-slice configuration remain outstanding.
- 2.13.1–3 pp.171–194: offline unassigned typed tag declarations; REAL32/UINT16 plus INT16 and BOOL register encodings; named Hydra CSV; sorting and filtering; direct tag-to-pin binding and generated labels. Standalone I/O connectors, full process-image model and Siemens file imports remain outstanding. Unassigned tags block coupling activation, not offline compilation.
- 3.3.1 pp.246–248: library scope dropdown, grouped scope/category, description search, used-in-project filter, and context launch of HydraDEV on selected source. User/global are folders within shared Libraries; full project-local library and archive remain outstanding. Basic stays editable by design.
- Windows acceptance pending; portable tests exercise typed TCP traffic, serialization, CSV and atomic binding, not graphical interaction. See Release_v0.14.0.md.

## v0.14.1 stabilization delta

- 3.2 pp.216–245: transactional connected-object deletion with undo, cross-chart stub disconnection and consistent fallback wire geometry. Multi-selection, full route editing and standalone graphics remain partial/outstanding.
- 2.13 pp.171–204: preserve tag declarations when removing assignments or objects, refresh filtered/sorted selection by symbol, guard activation, enforce PLC ownership of mapped parameters and retain idle TCP clients. One local Modbus coupling only; independent connector objects and Siemens adapters remain outstanding.
- 3.3.1 pp.246–248 and CTE workflow: preserve library selection and prevent source collision on Save As; correct completion replacement and suppress completion in non-code regions. Independent project library and semantic IntelliSense remain outstanding.
- Portable verification: 25/25 stages, including expected-failure negative control. Windows build and desktop acceptance pending. See `Release_v0.14.1.md` and `TestResults/v0.14.1-portable/` in the project.

## v0.14.2 stabilization delta

- §§ 1.5, 3.1–3.2: preserve pending wire across offline chart switching, independent session viewport, transactional object and chart subtree rename, stale selection cleanup. Implicit folder renaming, standalone routing handles, multi-selection and full docking remain partial.
- § 2.13: direction-first pin hit testing, explicit reassignment confirmation, refresh after project changes; independent movable I/O connectors and multiple stations remain outstanding.
- Portable verification: 27/27 stages, including expected-failure control and native cross-chart output 14. Windows build and desktop execution pending. See `Release_v0.14.2.md`.
