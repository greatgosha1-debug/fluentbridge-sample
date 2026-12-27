# FluentBridge

FluentBridge displays two English speech streams in separate panels with their
French translations. This Windows desktop sample creates both voices locally.
The labels Microphone and System identify two synthetic inputs. The app never
opens a microphone, records desktop audio or sends speech to a cloud service.

FluentBridge is an existing project with a development history that predates
this sample. This clean edition starts a fresh Git history. It was prepared
for public review and independent study by people exploring similar systems.

The C++/Qt client sends audio to Python over local UDP. Python runs Windows
Speech recognition, looks up translations and sends updates back over a
WebSocket. Each scenario fixes the input phrases and the translation rules.
The installed voices and recognizer can affect the audio, interim hypotheses
and final results. The table below shows the expected results.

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

## Licensing and dependencies

This edition supplies no project license and makes no claim of open-source
reuse rights. Third-party dependencies, including Qt, Windows Speech,
pythonnet, websockets and Conan, are installed separately and remain under
their own terms.
