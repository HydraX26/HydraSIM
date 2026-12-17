# HYD-SPEC-007 / 009 — Runtime v0.5 implementation notes

## Scope

Native C++20, one Visual Studio solution, two applications, no added external dependencies and no equipment components. This release adds a bounded dense nonlinear solver, signal time slices, medium reference properties, persistent scratch storage and cycle diagnostics. It does not complete the entire physical model specification.

## Hydraulic contract

Each connected node has a shared pressure in Pa; a pressure boundary fixes it. A branch is always a two-port object. Its developer returns `BranchLaw {conductance, head, quadratic}`; the optional third member defaults to zero. For positive conductance G and nonnegative R, the pressure drop after subtracting head H is `d = pA - pB - H = q/G + R*q*abs(q)`. q is volume flow in m³/s, positive A to B. R has units Pa/(m³/s)². G=0 closes the branch; negative G/R or nonfinite values are invalid. The runtime does not compute G/R/H from geometry; that is the user's component responsibility.

At junctions, the residual is the signed sum of outgoing flows. For a fixed-density fluid, this is equivalent to mass conservation. Boundary nodes are not constrained to zero net flow. The analytic slope is `dq/dd = 1/sqrt((1/G)^2 + 4*R*abs(d))`; the linear limit is G. Newton corrections use row scaling and partial pivoting, then backtrack until the maximum absolute free-node residual decreases or convergence is reached. Acceptance requires every free-node residual to satisfy `abs(residual) <= absolute + relative*sum(abs(incident flows))`. The defaults are 40 corrections, 1e-10 m³/s absolute and 1e-8 relative. The last accepted pressure is the initial guess at the next step. A graph reachability check rejects nodes lacking a pressure reference through open branches, even if an arbitrary pressure would happen to give zero flow. No compressibility or pressure hold-up model is implied.

Branch coefficients and tank reference pressures are evaluated once per base step from current component data; they are not recomputed during Newton iterations. This is a limited passive monotonic law with an optional head term, not arbitrary pump curves, two-phase flow, transient momentum, stiff ODE/DAE solving, or a full thermodynamic model. A failed solve does not commit pressures, flows, clock counters or declared component state. Arbitrary external side effects from component C++ cannot be rolled back. Trace messages remain visible even if a step is rejected.

## Runtime ordering and rates

At each base tick: evaluate pressure boundaries and branch laws, solve hydraulic network, update physical components and ports, then evaluate due signal components in precomputed dependency order, finally validate finite fields and commit time/state. Signal rates are integer multiples of the base step. A skipped signal object holds its prior outputs and internal state. At a due tick, its inputs are sampled from the currently available source values and its `dt` equals accumulated base steps; `time` is the beginning of that effective interval. This is sample-and-hold scheduling, not continuous interpolation of signal inputs. Rate metadata is available in HydraDEV and HydraPLANT; physical objects are currently forced to the base rate. Signal destinations are still restricted to signal components, and arbitrary physical/logic feedback coupling needs a future SDK extension.

`refresh` calls all behaviours with zero dt and does not advance clocks. Component authors must respect the zero-dt contract. Activation migrates declared states with matching identity/schema and simulation time, but resets rate clocks and pressure warm starts. Offline parameters remain authoritative. Any partial multirate interval is discarded on activation. No post-commit rollback command, snapshot persistence, or event-driven scheduling is included.

## Memory and diagnostics

The generated module owns a current model, a candidate model and solver workspace, created once on the heap. Each successful tick copies current to candidate and commits only after validation. The dense matrix has O(N²) storage and O(N³) worst-case correction cost; the existing 128-node / 1000-object cap remains. No claims of lower energy than SIMIT or hard real-time performance are made. Independent hydraulic islands are checked but not solved separately yet. The trace records error class, solver iteration count and maximum absolute residual. Scheduler warns when execution overruns the base step and pauses. Native calculation timing excludes GUI refresh and external scheduling delays; cycle counters count successful steps. Stats reset on load/reset.

## Verification

The supplied tests use numerical arrays and metadata-only fixtures, not published equipment components. Portable tests exercise the solver, clock, configuration and source generation. The Windows build script runs the core and native empty-module deployment tests using the installed MSVC. Actual Windows GUI and toolchain verification is still required.

Delivery verification: GCC C++20 with warnings enabled passed the portable regression suite and compiled/loaded an empty native shared module. Clang AddressSanitizer/UndefinedBehaviorSanitizer passed the portable regression suite. A temporary synthetic SDK test stub (not in the ZIP and not published as a component) also verified generated nonempty signal code and held outputs at a 3-tick cadence. Windows-native GUI and MSVC were not executed.
