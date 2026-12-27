# Build the Windows desktop client

Use an x64 Windows machine. The release profile targets Visual Studio 2022
Build Tools with the MSVC v143 14.44 toolset, the Windows SDK and C++ CMake
tools for Windows (including Ninja). Put CMake 3.24 or later on PATH. The
launcher and speech prerequisites are listed in [README.md](README.md).

## Build from PowerShell

Start in the sample root. Use the Python environment from the README or make
one with `py -3.12 -m venv .venv` first. These commands only change the
current shell's environment. Choose a short writable path for the Conan
cache, as Qt's generated filenames can exceed Windows path limits.

```powershell
.\.venv\Scripts\python.exe -m pip install conan==2.25.2
$env:Path = (Resolve-Path .\.venv\Scripts).Path + ';' + $env:Path
$env:CONAN_HOME = 'C:\fb-cache'
.\scripts\build-native.cmd
```

Conan resolves the pinned Qt 6.6.0 recipe and dependencies from ConanCenter.
A cold cache may require a lengthy Qt build from source. The lockfile
selects package recipes, and the two profiles select the compiler, runtime,
build type and Ninja generator. The script activates MSVC for the build
process, configures CMake, links the executable and stages the required
Qt DLLs and platform plugins in `build/Release`.

For an existing cache containing the matching package and recipes, set
`CONAN_HOME` to that directory and use the following command. It fails on
a missing binary without contacting a remote or rebuilding Qt.

```powershell
.\scripts\build-native.cmd --offline
```

## Check the client

Run these commands with the Python dependencies installed. The first checks
the deployed Qt runtime. The second runs the two-source end-to-end check.

```powershell
.\build\Release\fluentbridge_ui.exe --check --help
.\.venv\Scripts\python.exe run.py --check
```

For the visible window, run `.\.venv\Scripts\python.exe run.py`. The launcher
allocates the loopback ports and creates two synthetic WAV files. Leave the
executable and the Qt runtime together. No global Qt installation is required.

## Native behavior and diagnostics

- Each input must be an uncompressed mono 16 kHz PCM16 WAV under 1 MiB.
  The client waits for its WebSocket connection before sending each stream
  at 32 ms intervals. Each little-endian UDP packet contains a 32-bit sequence,
  64-bit timestamp in milliseconds, 16-bit valid byte count and 1,024-byte
  buffer. A zero count ends a stream. This marker is specific to the sample.
- The Qt model searches backward for the same source's open row. Each
  hypothesis replaces its text until the final message closes that row.
  JSON lines report the row index, source, original, translation and finality.
- Check mode uses the offscreen platform plugin and the same widgets as the
  normal window. It requires an interim and a final for both sources, checks
  that two visible rows match the model and verifies that installed Windows
  fonts contain the displayed glyphs. A refused connection,
  malformed event, incomplete stream or 60-second timeout fails the check.
- If Conan cannot locate the compiler, verify that the 14.44 toolset and
  Windows SDK are installed. For a platform plugin error, check that
  `build/Release/platforms` contains both `qwindows.dll` and `qoffscreen.dll`.
  A clean build in a new checkout restages the runtime.
