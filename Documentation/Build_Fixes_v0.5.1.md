# HydraSIM 0.5.1 — Windows build maintenance

The supplied Release x64 log confirms that native Visual Studio MSBuild and MSVC 14.44 were found and launched. No toolchain reinstall or .NET build is necessary for the reported failures.

- C2121 and cascading syntax errors in App.cpp: preprocessor directives inside the Windows SDK CreateWindowW macro argument list. Select the title before the call. C3536 is likely a cascading error.
- C4996 / STL4021 in NativeBuild.cpp: replace deprecated filesystem u8path with a C++20 path constructed from std::u8string, preserving UTF-8.
- C4244 and C4267: intentional numeric conversions in App.cpp and size_t object indices in Generate.cpp.
- Disable automatic vcpkg integration, which appeared in the build log. No external packages required.

No new components, SDK ABI changes or project format changes.

## Verification
The portable core was rebuilt with GCC C++20, -O2 -Wall -Wextra -pedantic. The core suite passed. An empty generated plant was compiled into a native shared module and successfully loaded and executed by the test suite. Windows-specific files cannot be compiled with the Windows SDK or MSVC in the available Linux environment. Actual Windows solution build, UI and MSVC native compilation smoke test remain pending.

## Rebuild on Windows
Extract the complete 0.5.1 archive in a fresh directory, enter its HydraSIM folder in PowerShell, and run build.cmd (with the relative path prefix). If it fails, send the new .hydra/logs/solution-Release.log and, for failures after the solution build, the HydraTests trace and compiler log from .hydra/builds/.
