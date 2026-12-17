# v0.15.2 — Library engineering and chart tabs

Build identity: P152-LIBRARIES-03. Baseline v0.15.1. Manual V2607 pp. 246–248 (library roots and project libraries), and editor management requirements in HYD-AUDIT-0142.

## Working workflow
1. Save a plant into a project filename. In the Components tree, right-click a type and choose Copy selected type to project, or Copy all used types to project. The sibling directory `<plant>.hplant.library` contains a separate metadata and C++ source copy for each type. Already-local types are never overwritten by the copy operation.
2. Expand Project components. Open a type in HydraDEV; edit, compile and publish. Publishing an opened project copy replaces only its local directory after successful compilation and archives the previous revision. Refresh HydraPLANT to read the revised library, then compile and load. Online revisions remain unchanged until deployment.
3. New shared types publish into `Libraries/User`; Engineering > Publish new type to Global library publishes a new distinct type into `Libraries/Global`. Existing standard types remain editable and publish in place after confirmation. A same-name project type takes precedence over its shared counterpart; the shared type is not separately listed while shadowed.
4. Save As clones the whole local library including unused types. A destination with an existing sidecar is rejected rather than silently merged. Move the plant and its sibling sidecar together. File replacement is staged; copying a batch rolls back newly installed type folders on failure. Native publishing stages in the target filesystem, including for projects on other drives.
5. Right-click a chart tab and choose Close chart tab (keep chart). The model is unchanged, an adjacent tab is selected, and the chart can be reopened through the project tree. Last chart stays open. Closures are per session and reset on opening another plant or loading a new revision. Contextual editor closure now targets the right-clicked editor.

## Evidence
Final portable test run: 29/29 stages passed, 334 unique assertion locations/labels, 50.84 s total stage time. The native project override fixture modifies only the local Constant source to return Value + 1. With Value=7, ADD receives 8 twice and returns 16; the standard fixture still returns 14. The missing-wire negative control correctly fails the ordinary verifier. Actual report accompanies release.

Windows/MSVC build, native publishing, dialog interaction and graphical rendering were not executed here. The desktop workspace test includes observing context menus, dispatching copy/close commands, verifying the sidecar, Save As and reopening a chart via an actual tree click. This is acceptance test source, not a pass claim.

## Deliberate limitations
- Sidecar storage rather than a single project archive. Full archive/retrieve, dependency manifests and arbitrary additional source/assets are not implemented. Supported component sources remain one local .hpp and .hcomp per type.
- Library User and Global folders live under the shared installation/source tree. External mounted directories and stable qualified type identities remain pending. A local type shadows, rather than coexists with, the same-named shared type.
- Manual Refresh is required after another process edits/publishes a type. Local copy/publish operations change filesystem assets and are not part of plant undo history. Multiple simultaneous writers are not supported.
- Chart tab closure is not full docking, detachable views or persisted open-editor sessions.
- No additional components, physical models, dependencies, executable projects, ABI changes or plant serialization format changes.
