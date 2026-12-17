# Verification methods and evidence

## What the previous result established

The v0.12.0 portable runner built shared modules on Linux and exercised the C++ model, engine and verifier. Its wiring case called the connection routine directly. The recorded result of 14 was a numerical engine observation. No Windows UI session contributed to the 23-stage report. The old desktop coverage code added a control ID to its hit set immediately after posting BM_CLICK. Its wording overstated what a queued message established. The old shutdown test could also report an expected process exit as a failure while waiting for the discard dialog to disappear. A particular user's first failure requires their Windows run evidence.

## Source correspondence

The reference is the supplied HydraStudio 0.14.1 Rev51 source distribution. The WPF implementation is under `src/HydraDesignerWpf/`. HydraSIM implements the corresponding methods in its existing Win32 projects.

| HydraStudio source | Method observed | HydraSIM implementation |
| --- | --- | --- |
| `Views/ProductTestWindow.xaml` and `Services/ProductTestRunner.Selection.cs` | Select cases by catalog ID and isolate a highlighted case | `Shared/TestCatalog.hpp`, `TestControl.hpp` and `Verification.hpp` persist named cases and reject an empty, unknown or duplicate selection |
| `Services/ProductTestRunner.WorkspaceEditing.cs` and `Controls/DesignerSurface/DesignerSurfaceControl.Automation.cs` | Display an isolated editor, wait for a rendered surface, inspect production visuals and check model state | `Shared/App.cpp` records pins emitted by the production renderer in a disposable fixture. `Tests/DesktopTests.cpp` asks the visible chart for a named fixture pin by object and field index, sends Windows pointer input and reads back chart, file and runtime state |
| `Services/ProductTestImaging.cs` and `ProductTestRunner.WorkspaceEditing.cs` | Retain visual evidence alongside assertions | The pin case samples the inter-block route before and after the click, counts wire-colored pixels, and saves the window capture and serialized plant. The deployed case retains a second capture |
| `Services/ProductTestRunner.Execution.cs` and `tools/testing/acceptance/IN_STUDIO.md` | Execute a selected plan, retain per-case evidence, handle cancellation and report unselected cases | HTML detail per selected case, JSON Lines observations, worker timeline, selected-ID receipt, and full case matrix. Windows input blocked by coverage or focus is recorded as BLOCKED. A missing terminal receipt cannot qualify a run |

HydraStudio uses multiple methods. For example, its workspace test raises a WPF button event and inspects the editor model. Its current guide explicitly describes canvas cases that invoke production gesture helpers. In HydraSIM, the main-button and pin tests use Windows pointer input. Several other interactions still use native control messages, including file pickers, menu dispatch and editor field entry.

## Reproducing the fault check

Start with PIN-001 on an unlocked Windows desktop. The runner opens the regular plant editor on disposable data and obtains endpoint coordinates from the last chart paint. It checks the clear route between Source.Y and Sum.X1, clicks the two pins, checks the model connection and samples the visible route again. The test also starts a second connection from a labeled input, checks an invalid pair, cancels, undoes and redoes a wire, then reopens the serialized data with the plant parser. PIN-RUNTIME-001 additionally compiles, deploys and steps the plant and reads the numerical Sum.Y displayed by the runtime. Main-window button coverage requires a receipt at the receiving application's command handler. Workflow assertions independently check the outcome.

The portable suite has a negative control. It generates two otherwise identical plants, removes the second wire from one, compiles both and invokes the same output verifier. The negative control qualifies only if the verifier reports 7 instead of 14 and exits with its specific failed assertion. The verifier's intentional failing assertion is retained in that stage's report.

The included portable report comes from Linux. Windows builds, live pointer playback, window captures and visual sampling still need execution on a Windows desktop. Each Windows run writes its own evidence. The first failing case's HTML, the last steps in run.log and the corresponding desktop.jsonl records identify where that run stopped.
