# FluentBridge

FluentBridge is an existing speech translation project. This Windows desktop
sample starts a clean Git history for public study and reuse. It shows how
the C++/Qt client and Python backend turn two audio streams into separate
English transcripts and French translations.

Both inputs are synthetic. Microphone and System are channel labels. The
sample generates speech locally and never opens a microphone, records desktop
audio or sends speech to a cloud service.

Each scenario fixes the two input phrases. Windows Speech recognizes the
received audio against a four-phrase grammar. A fixed dictionary supplies
the French translations. The scenarios and dictionary are deterministic.
Installed voices and the recognizer can change the audio, interim hypotheses,
timing and final results. The table below gives the expected results.

The app needs no configuration file, secrets or credentials. Never put API
keys or recordings in this repository.

## What you will see

Run the desktop app and watch each panel change from Waiting to Interim to
Final. A new hypothesis updates the same panel. The two sources can finish
in either order. Close the window to end the session.

| Scenario | Source | Recognized speech | French text |
| --- | --- | --- | --- |
| default | Microphone | good morning everyone | Bonjour à tous |
| default | System | welcome to the meeting | Bienvenue à la réunion |
| alternate | Microphone | thank you very much | Merci beaucoup |
| alternate | System | have a nice day | Bonne journée |

## Requirements

- Windows x64 desktop, CPython 3.12 x64 with the Python launcher and
  .NET Framework 4.8 with System.Speech.
- An installed Windows desktop English (United States) speech recognizer and
  at least one enabled en-US desktop voice. With two voices the app uses a
  different one for each input. Windows Speech needs access to the normal
  desktop speech services even though all input and output is in memory or files.
- Visual Studio 2022 Build Tools with MSVC v143 14.44, Windows SDK and C++
  CMake tools including Ninja. Install CMake 3.24 or newer on PATH.
- Initial package installation uses PyPI and ConanCenter. Once built, the
  app uses only local resources. No account or API configuration is needed.

## Set up and run

In PowerShell at the repository root, create the local Python environment.
Choose a short writable Conan cache path. If the cache already contains the
locked packages, use `--offline` on the build command. See [BUILD.md](BUILD.md)
for toolchain details and cold-cache costs.

The verified Windows build used an existing Conan cache. A build starting
from an empty cache has not been verified.

```powershell
py -3.12 -m venv .venv
.\.venv\Scripts\python.exe -m pip install -r requirements.txt conan==2.25.2
$env:Path = (Resolve-Path .\.venv\Scripts).Path + ';' + $env:Path
$env:CONAN_HOME = 'C:\fb-cache'
.\scripts\build-native.cmd
.\.venv\Scripts\python.exe run.py
```

To change both synthetic utterances, run the second scenario.

```powershell
.\.venv\Scripts\python.exe run.py --scenario alternate
```

## Verify a build

The first command tests packet handling, recognition of silence, translation
and the event format. The next two exercise the application with the same Qt
widgets offscreen. For the screenshot, choose a new PNG filename in an
existing directory.

```powershell
.\.venv\Scripts\python.exe -m unittest discover -s tests -v
.\.venv\Scripts\python.exe run.py --check
.\.venv\Scripts\python.exe run.py --check --scenario alternate --screenshot build\alternate.png
```

Look for one JSON line per Qt model update. Each source must have an interim
update followed by exactly one final on the same row. The native app checks
the displayed labels against the model. Python checks the received audio and
recognized final text against the synthetic inputs. A successful check exits
with code 0. The exact hypotheses and row order can vary.

## How the application works

1. [run.py](run.py) creates two temporary mono 16 kHz PCM16 WAV files using
   Windows speech synthesis. It binds two UDP ports and one WebSocket port
   on IPv4 loopback, then launches the C++ client with those ports and paths.
2. [AudioFeed](native/AudioFeed.cpp) reads both files and sends a packed
   1,038-byte FluentBridge datagram per active source every 32 ms. An empty
   payload marks the end of that source's utterance.
3. [The Python pipeline](backend/pipeline.py) checks frame order, payload
   length and exact PCM bytes. It buffers one utterance per source and runs
   recognition independently on the received audio after the end marker.
4. [The speech adapter](backend/speech.py) gives the Windows recognizer the
   same four-phrase grammar on both channels. It collects real speech
   hypotheses and the final result. A fixed English-to-French phrasebook
   translates complete phrases and known prefixes. The backend spaces
   hypotheses 350 ms apart so they are easy to follow.
5. The WebSocket carries the source, original text, translation and finality
   to [ChatTranscriptModel](native/ChatTranscriptModel.cpp). Qt updates the
   open row for that source until it receives a final result.

## Scope and troubleshooting

This sample covers one short utterance per source. Its four phrases are the
entire recognition grammar. It does not translate arbitrary speech, capture
live devices, retain conversation history or connect to remote peers. Temporary
speech files are scoped to a session. Screenshots are written only on request.
The checks cover synthetic audio only. Live microphone and system audio
capture have not been verified in this edition.

If speech initialization fails, check the Windows desktop en-US language,
speech and voice components and use a normal desktop session. A restricted
process may lack access to Windows Speech. If the Qt client is missing or a
platform plugin cannot load, follow the [native build diagnostics](BUILD.md).
If a check fails, compare the final events with the table above and keep the
terminal error. A missing interim event, incomplete packet stream or unexpected
recognized phrase fails the check.

Qt may report `No functional TLS backend was found` on the desktop. The
sample uses a plain WebSocket on loopback only. Secure WebSockets and remote
connections are outside the tested workflow.

## License and reuse

The [MIT License](LICENSE) covers the project-authored source code and
documentation in this sample. Keep the copyright and permission notices
with copies or substantial portions of the software.

### Third-party dependencies

The following components are installed separately and retain their own
terms. The links identify upstream notices or package metadata for the
[Python requirements](requirements.txt) and [native build](conanfile.txt).

| Component | License or terms |
| --- | --- |
| Qt 6.6.0 Core, GUI, Widgets, Network, WebSockets and platform plugins | [Qt licensing](https://doc.qt.io/qt-6/licensing.html), [WebSockets terms](https://doc.qt.io/qt-6/qtwebsockets-index.html) and [third-party notices](https://doc.qt.io/qt-6/licenses-used-in-qt.html). Check the LGPL, GPL or commercial terms applicable to the installed modules. |
| CPython 3.12 | [Python license and incorporated software notices](https://docs.python.org/3.12/license.html) |
| [websockets 15.0.1](https://pypi.org/project/websockets/15.0.1/) and [pycparser 3.12](https://pypi.org/project/pycparser/3.12/) | BSD-3-Clause |
| [pythonnet 3.0.5](https://pypi.org/project/pythonnet/3.0.5/) and [clr_loader 0.2.10](https://pypi.org/project/clr-loader/0.2.10/) | MIT |
| [cffi 2.1.1](https://pypi.org/project/cffi/2.1.1/) | MIT-0 |
| Conan 2.25.2, CMake and Ninja | [Conan MIT](https://github.com/conan-io/conan/blob/develop2/LICENSE.md), [CMake BSD-3-Clause](https://cmake.org/licensing/) and [Ninja Apache-2.0](https://github.com/ninja-build/ninja/blob/master/COPYING) |
| Windows, .NET Framework, System.Speech, voices and fonts | [Microsoft product terms](https://www.microsoft.com/en-us/useterms) for the installed components |
| Visual Studio Build Tools, MSVC and Windows SDK | [Visual Studio license terms](https://visualstudio.microsoft.com/license-terms/) and the applicable SDK terms |

This repository contains source files only. The build copies Qt DLLs and
plugins into the local build directory. The project's MIT license grants
no rights to redistribute those files, Windows components or other third-party
software. Before sharing a binary, check the notices and distribution terms
for the exact packages, plugins and transitive dependencies in your build.
