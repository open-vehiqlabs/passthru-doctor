# PassThru Doctor

PassThru Doctor checks the pass-thru drivers installed on a Windows PC, for SAE J2534 pass-thru devices. It finds the problems that keep a diagnostic or programming program from using a device and says, in plain English, how to fix each one. It is free and open source under the Apache License 2.0.

Project page: <https://github.com/open-vehiqlabs/passthru-doctor>

## What it checks

For every driver registration it finds, PassThru Doctor checks:

- **The registration.** It reads both registry views of 64-bit Windows: the one 64-bit programs see and the one 32-bit programs see (`WOW6432Node`). It reads the API 04.04 layout (`PassThruSupport.04.04`) and the older API 02.02 layout (`PassThruSupport`), and reports values that are missing, empty or of the wrong type: the vendor, the name, the configuration program, the driver DLL (`FunctionLibrary`) and the protocols the device lists.
- **The driver DLL.** It checks that the DLL exists, that it is a Windows DLL that is not damaged, that it is built for the programs it is registered for (a 32-bit DLL in the 64-bit registry, or the other way round, cannot be loaded), and that it exports every function of the interface by its plain name. It looks for the DLL where the programs of the registration's view would. For 32-bit programs, `%ProgramFiles%` and `%CommonProgramFiles%` in the path are the `(x86)` folders, `Sysnative` is `System32`, and `System32` is `SysWOW64`, except for its folders `catroot`, `catroot2`, `driverstore`, `drivers\etc`, `logfiles` and `spool`, which Windows does not redirect. For 64-bit programs, `%ProgramFiles%` and `%CommonProgramFiles%` are the 64-bit folders, and a path through `Sysnative`, which only 32-bit programs see, is reported as one they cannot load. Other variables, such as `%PROCESSOR_ARCHITECTURE%`, name no folder and are expanded as PassThru Doctor itself sees them.
- **The digital signature.** It checks whether the DLL is signed, whether the signature is valid and who signed it. It looks at the signature in the file and at the catalogs of Windows. It does not go online for this.
- **Duplicates and conflicts.** It reports two registrations with the same name, one DLL registered for both 32-bit and 64-bit programs, and devices that only 32-bit or only 64-bit programs can use.
- **A program you name.** With `--for`, it reads the program's `.exe` (also a .NET program) and tells whether it runs as a 32-bit or 64-bit program and which devices it can use.
- **The device itself**, only when you ask for it with `--open`. It loads the driver in a separate helper process of the right bitness, opens the device, reads the firmware, DLL and API versions, reads the battery voltage on pin 16 of the vehicle connector, and closes the device. For the voltage it checks only what the standard asks of the driver: millivolts, rounded to a tenth of a volt. It reports the value but does not judge whether it is high or low. It never opens a protocol channel and never sends a message to a vehicle. If the driver crashes or hangs, only the helper process is affected; PassThru Doctor stops it and reports what happened. The helper looks for the DLLs that a driver imports, and for the DLLs it loads while it runs, only in the driver's own folder, in folders the driver adds itself, and in System32. It never searches the folder of PassThru Doctor, the current folder or `PATH`.

Registrations for API 05.00 are named in the report, with the registry view they are in, but this version does not check them.

## Download

Each [release](https://github.com/open-vehiqlabs/passthru-doctor/releases) has these files:

| File | What it holds |
| --- | --- |
| `passthru-doctor-<version>-windows.zip` | `passthru-doctor.exe`, `passthru-doctor-x86.exe` and the licence, in one archive. |
| `passthru-doctor.exe` | The program for 64-bit Windows. |
| `passthru-doctor-x86.exe` | The program for 32-bit Windows, and the helper that `passthru-doctor.exe` uses to check 32-bit drivers. |
| `SHA256SUMS` | The SHA-256 sum of each of the other files. |

To check a file, run `Get-FileHash <file> -Algorithm SHA256` in PowerShell and compare the value with the line for that file in `SHA256SUMS`. The release workflow builds the files of a tag twice and requires the same bytes from both builds.

## How to run

PassThru Doctor runs on Windows 10 or later. Extract the zip into a folder, or download `passthru-doctor.exe` and `passthru-doctor-x86.exe` into one folder, and run, in a command prompt:

```
passthru-doctor
```

On 32-bit Windows, run `passthru-doctor-x86` instead. On 64-bit Windows keep both files together: `passthru-doctor.exe` uses `passthru-doctor-x86.exe` to check 32-bit drivers.

| Option | What it does |
| --- | --- |
| `--open NAME` | Also checks the device `NAME` (the name of the registration, as the report shows it). Repeat it for more devices. The device must be connected to the PC. |
| `--open-all` | Checks every device with an API 04.04 registration in the same way. |
| `--for PROGRAM` | Tells whether `PROGRAM`, an `.exe` file, can use the installed drivers. |
| `--timeout SECONDS` | How long a device check may take before it is stopped (1 to 600, default 20). |
| `--json` | Prints the report as JSON instead of text. |
| `--version`, `--help` | Print the version or the help. |

The exit status is 0 when no error is found, 1 when errors are found, and 2 when the command line is wrong or the check cannot run.

## Sample report

The names in this sample are invented.

```
PassThru Doctor 1.0.2, for SAE J2534 pass-thru devices
Windows: x64, 64-bit and 32-bit registrations

Registration 1 of 1: Example Tools - Model 7
  For:           32-bit programs, API 04.04
  Key:           HKLM\SOFTWARE\WOW6432Node\PassThruSupport.04.04\Example Tools - Model 7
  Vendor:        Example Tools
  Name:          Model 7
  Driver:        C:\Program Files (x86)\Example Tools\EXMPL32.dll
  Built for:     x86
  Signature:     valid (embedded), signed by Example Tools Ltd
  Protocols:     CAN 2, ISO15765 2, J1850VPW 1
  Configuration: C:\Program Files (x86)\Example Tools\Setup.exe
  Device check:  completed, firmware "3.2", DLL "1.4.0", API "04.04", battery 12.6 V
  NOTE     Only 32-bit programs can use this device: its driver is registered only for 32-bit programs.
           Fix: If your program is 64-bit, install the vendor's 64-bit driver.
  WARNING  C:\Example OEM\Programmer.exe runs as a 64-bit (x64) program and cannot see this registration, which is for 32-bit programs.
           Fix: Install the vendor's 64-bit driver, or use the 32-bit version of the program.

Program: C:\Example OEM\Programmer.exe runs as a 64-bit (x64) program and can use: no device

General findings:
  ERROR    C:\Example OEM\Programmer.exe runs as a 64-bit (x64) program, and no pass-thru driver that it can load is registered.
           Fix: Install the driver of your device in the version this program needs, as the findings of each registration say.

Summary: 1 error(s), 1 warning(s), 1 note(s).
```

## Privacy

PassThru Doctor does not use the network and sends nothing anywhere: no telemetry, no update check, no online certificate check. It only reads the registry, the driver files and, when you ask for it, the device. The report stays on your PC unless you share it.

## Building

The build needs the Visual Studio 2022 C++ build tools with the Windows SDK, CMake 3.24 or later, Ninja, Python 3 and LLVM 23.1.7 (`clang-cl`, `lld-link`, `llvm-rc`, `llvm-lib`, `clang-format`, `clang-tidy`, `clang-query`, `llvm-cov`, `llvm-profdata`) on `PATH`. The tool itself depends on nothing but Windows; the language runtime is linked statically.

```
powershell -ExecutionPolicy Bypass -File tools/build.ps1 all
```

`all` runs every check in turn; each can also run alone:

| Task | What it does |
| --- | --- |
| `format` | `clang-format` must find nothing to change, and `tools/rules.py` checks the conventions: at most 250 lines in a source file, no comment except a standard clause tag that `registry/clauses.tsv` lists and a test also carries, lambdas that capture by name, no `using namespace` in a header, plain text files. |
| `test` | Builds the x86 and x64 tool and the fake drivers the tests use, and runs the tests of both, each also against the helper of the other bitness. |
| `tidy` | `clang-tidy` with `.clang-tidy`, warnings as errors, and `tools/finals.py`, which requires every class to be `final` unless it is a base class. |
| `coverage` | Runs the tests with source-based coverage; every line, branch, function and region of `src/` and `apps/` must run. |
| `sanitize` | Runs the tests with AddressSanitizer and UndefinedBehaviorSanitizer. |
| `release` | Builds the release x86 and x64 tool twice in different folders, requires both builds to be identical byte for byte, and puts them with the licence into `build/dist`. `tools/archive.py` adds the zip, named with the version that the programs report; it stores the files uncompressed, in a fixed order, with a fixed time and the same attributes for each file, so its bytes depend only on the files it holds. `SHA256SUMS` lists the sums of both programs and the zip. The version of a release is set in `CMakeLists.txt` alone. |

`tools/e2e.ps1` runs the release build end to end on a real Windows machine: it writes driver registrations for the fake drivers into both registry views, runs both programs in every mode against them, checks the exit codes, the findings and the JSON, checks in the Windows Filtering Platform audit log that the programs open no network connection, after a loopback connection of its own shows that the log records connections, and removes everything it wrote and restores the audit setting it found. It changes `HKLM`, so it runs only in CI, on a throwaway machine, where the `e2e` job of the workflow sets `PASSTHRUDOCTOR_E2E=1`.

`tools/commits.sh <base>..<head>` checks commit messages: one line in plain English that ends with a period. In CI, `tools/ci-commits.sh <before> <head>` checks the commits a push adds, and every commit of the head when the commit before the push is unknown, as after a force push; `tools/ci-commits-tests.sh` tests that choice.

The fake drivers in `tests/fake/` fail in every way PassThru Doctor checks for: missing or decorated exports, a device that is not connected or in use, an open that fails, a crash, a hang, a driver that ends the process, battery voltages in the wrong unit or not rounded, a failing close, a driver that refuses to load, and drivers that load a DLL from their own folder while they run. One more fake driver is correct but exports a name of 4096 characters.

## Licence

PassThru Doctor is licensed under the [Apache License 2.0](LICENSE).

The names of standards and of other products appear only to say what PassThru Doctor works with. vehiqlabs is not affiliated with or endorsed by SAE International. Vendor and device names in a report come from the registry of the PC it runs on.

## About vehiqlabs

PassThru Doctor is made by [vehiqlabs](https://vehiqlabs.com), which builds vehicle diagnostic software and the [Vehicle Simulator](https://vehiqlabs.com/vehicle-simulator/), a complete vehicle in software.
