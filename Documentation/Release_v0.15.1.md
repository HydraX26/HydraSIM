# HydraSIM v0.15.1 — engineering shell, batch 2

Build: P151-EDITORS-02. Based on v0.15.0 and the HYD-AUDIT-0142 parity specification. Reference: SIMIT V2607, A5E56259345-AA, pp.25–26 (portal), 28–30 (workspace), 211–212 (project manager). No physical-model changes. This is native source, not a Windows-accepted release.

## Implemented

- HydraPLANT starts maximized in a native Portal editor (isolated test fixtures retain chart startup). Portal commands use unique control IDs and route to real new/open/example/project-view commands. Switching the portal does not replace the plant unless the engineer explicitly creates or opens a document; unsaved-change protection remains. The portal can be reopened from its toolbar button or File menu.
- Persistent offline editor strip: Charts, Project manager, PLC configuration and Portal. Selecting the tab restores the existing workspace without opening another instance; context menu and Close editor/Ctrl+W close the selected non-chart editor. New/open clears old project editor tabs. Chart tabs remain nested in the Charts workspace; this is not yet a general-purpose docking engine. Online and Compare retain their original modes.
- Adjustable properties area: drag the horizontal splitter; use the Properties toolbar toggle or Chart menu to show/hide. The layout file stores pane height and visibility in addition to the existing side widths. Old two-value layout files still load. Exact toolbar row count is calculated from the button widths, preventing row overlap. Chart actions are hidden in non-chart editors and in the online-only workspace; context menus remain available where appropriate.
- HydraDEV: synchronized native page tabs and component navigation tree, with native C++ line-number gutter reading actual Rich Edit line positions; active caret line is distinguished. The existing syntax coloring, completion, source editing and compilation continue unchanged. The gutter uses a native GDI paint path; charts and shell retain Direct2D/DirectWrite. The gutter refreshes at the existing UI timer cadence and on layout. No semantic language server or compiler-aware IntelliSense is added.
- The v0.15.0 native library TreeView, alpha icons, source preview and build identity remain in place. All 29 components remain editable. Three applications in one native Visual Studio solution.

## Windows acceptance — pending

Run `build.cmd Release` in a fresh extracted solution; confirm all three application titles display v0.15.1 [P151-EDITORS-02]. No Windows/MSVC/SDK toolchain was available in the development container. Do not treat the Linux portable report as proof of desktop success.

1. Normal HydraPLANT launch: maximized Portal with working buttons. Create an empty project; open the provided Signals example via the portal; verify all example buttons open their named plants. Opening a portal or clicking Project view must not alter draft bytes. Try opening another document with unsaved edits; cancel and verify the current draft remains.
2. Double-click Project manager in the tree; then open PLC configuration. Switch between Charts, Project manager and PLC configuration without duplicates; close the manager with its context menu or Ctrl+W. Ensure opening new project resets prior editor tabs. Verify offline edits and active online revision are independent.
3. Drag the properties splitter vertically; collapse and restore via toolbar; restart and verify the last height/visibility. Inspect toolbar wrapping at 100%, 150% and 200% DPI, narrow restored windows and maximized windows. No overlap, hidden command or clipped minimum-size chart. Verify chart click wiring, tag editing and drag/drop from library.
4. Open an existing editable component in HydraDEV. Switch between tree pages and tabs; confirm both selections match and the source buffer is not replaced. On the C++ page, scroll and edit, confirm line numbers track actual lines, and check syntax highlighting, completion and compiler diagnostic navigation. At narrow sizes verify all tab rows remain visible.
5. Use Testing > Select and run tests: WORKSPACE-001, PLANT-001, PIN-001, PIN-RUNTIME-001, RUNTIME-001, DEV-001, EDITOR-001. Updated desktop source exercises tab reopening/closing, portal buttons and contents, property visibility and synchronized HydraDEV pages. Existing complete-run button coverage audits actual handler receipts. These are prepared tests, not executed results.

## Portable verification

The final portable run executed 27/27 stages, 314 distinct assertion locations and labels. New checks cover editor view identity, duplicate prevention, closure, reset, property geometry and toolbar wrapping. Previous generated DLL-equivalent modules, hydraulic/thermal regressions, local TCP and the expected-failing missing-wire control passed. This does not establish Windows source compilation or actual visual/interaction parity.

## Remaining

Closable individual chart tabs, arbitrary docking/detachment, complete portal lifecycle/recent projects/archive management, grouped project tile view, true project-local library storage, Controls/Graphic/Macros/Templates/Projects task cards, standalone I/O objects, multiple stations, full code intelligence, and advanced virtual PLC integration remain outstanding. The 126-item backlog remains authoritative; none of the new requirements are marked Windows accepted. No project-format, ABI, communication, component-physics or executable-count changes.
