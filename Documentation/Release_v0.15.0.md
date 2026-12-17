# HydraSIM v0.15.0 — parity implementation batch 01

Build identity: **P150-SHELL-01**. Baseline: v0.14.2. Reference: SIMIT V2607 operating manual, A5E56259345-AA, pages 28–30 (workspace), 211–212 (project manager), 246–248 (component task card). The 126-item audit remains the governing backlog. This is a source implementation batch, not a Windows-accepted release.

## Build and identity

Run `build.cmd Release` from a fresh extracted solution. The script now requests a native MSBuild Rebuild, rather than an incremental Build. The title of each application contains v0.15.0 and P150-SHELL-01. HydraPLANT/HydraDEV also write the executable location and root to their session trace. HydraTrace starts maximized as the other two applications do. A version label is a release identifier, not a cryptographic proof that a binary was built from unmodified source.

## Implemented source changes

- Project navigation: named project root, project manager, Couplings with station settings and PLC tags, nested Charts, monitoring, snapshots, project settings, consistency check, compile/load. Project and Simulation buttons show separate trees; Compare retains the existing split. Action nodes invoke actual existing commands. Missing scripting, archive, find/replace and multiple station functions are not presented as working nodes. Tree state is preserved in memory by logical node path rather than stale HWND item handles.
- Components: native Win32 TreeView replaces the grouped flat ListView. Basic, User, Global, Used in project roots; expandable directory categories, filtered leaves, preview, drag to chart, double-click insert, context Open in HydraDEV. Search expands matching branches and restores unfiltered branch state. Used in project is a reference view, not an archived project library. No independent project storage added.
- HydraDEV: native component tree replaces list box; actual page selections preserve editor buffer, symbol editor and metadata. No changes to the C++ behavior interface or completion engine in this batch.
- Icons: new original 32-bit alpha icon pixel data, with transparent pixels zeroed; DPI-scaled image lists replace magenta color-key GDI bitmaps. Native controls use the new list and distinct node icons. Direct2D heading bars have stronger offline/online contrast. Task tabs can wrap on narrower panels. Persistent chart/property summary is visible when no object is selected.
- New/open project returns to offline view; canceling Open leaves the current editor intact. Runtime is not reset by offline New/Open. Previous library and simulation formats unchanged.

## Windows acceptance (not executed in the development container)

1. Run `build.cmd Release`. Verify all three titles show `v0.15.0 [P150-SHELL-01]`, and the session trace gives the intended executable folder. Verify all launch maximized.
2. Open an empty plant. Confirm Project manager, Couplings / VirtualPLC / Station settings / PLC tags, Charts / Main, Monitoring and Snapshots are visible; double-click manager and station. Open and close the coupling editor, then return to Main.
3. In Components expand Basic components / AnalogBasic, select ADD, inspect preview, drag ADD to Main and open its editable definition with context menu. Filter Constant, verify only matching leaves; clear search and check expansion state. Used in project must track the actual referenced types.
4. Open HydraDEV, select each of the seven page leaves in the new tree, open a supplied component, verify code and symbols persist when switching pages. Test component defaults; publish a duplicate, refresh library in HydraPLANT.
5. At 100%, 150% and 200% Windows DPI (where supported), check icon transparency, selection legibility, tree indentation, wrapping and panel dimensions. Inspect actual rendered icons, not the portable icon arrays alone. Repeat at a narrow restored window size.
6. Run Testing > Select and run tests. Relevant cases PLANT-001, WORKSPACE-001, PIN-001, PIN-RUNTIME-001, RUNTIME-001, DEV-001, EDITOR-001. Updated desktop tests exercise tree clicks via actual SendInput, check real tree structure and sample visible icon pixels. These tests are Windows-only. Review generated evidence and failures, not just exit status.

## Verified in the available environment

The complete portable C++ suite executed 27 stages successfully. This includes checks on alpha pixel data, library category/filter/reference construction, release identity, all compiled example modules, actual loopback TCP and the expected-failing missing-wire control. See the included latest portable report. No claim of MSVC build success, Windows visual parity, Windows desktop test success or DPI behavior is made. The desktop source changes are uncompiled here.

## Remaining parity gaps

The shell does not yet include a startup portal, general dockable editor host, closable independent editor tabs, detachable windows, full contextual toolbar or resizable/collapsible property area. Project manager remains its existing grouped table. Library locations and type identities remain partial; Controls, Graphic, Macros, Templates and Projects task cards are not complete. Project-local storage, independent I/O connector objects, multiple stations and PLCSIM Advanced remain missing. Full semantic code intelligence remains missing. Do not mark the audit requirements accepted until their Windows evidence exists. No new physical components or communications protocols, new executable projects, or additional runtime dependencies were introduced.
