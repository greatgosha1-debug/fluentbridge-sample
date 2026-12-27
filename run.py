"""Start the synthetic two-source FluentBridge desktop sample."""

import argparse
import asyncio
from pathlib import Path
import sys
from tempfile import TemporaryDirectory

from websockets.asyncio.server import serve

from backend.pipeline import HOST, audio_ingestion_worker, listener
from backend.speech import synthesize

APP = Path(__file__).resolve().parent / "build" / "Release" / "fluentbridge_ui.exe"
SCENARIOS = {
    "default": ("good morning everyone", "welcome to the meeting"),
    "alternate": ("thank you very much", "have a nice day"),
}


async def run(args):
    if not APP.is_file():
        raise RuntimeError("Missing Qt client. Run scripts\\build-native.cmd first.")
    expected = SCENARIOS[args.scenario]
    connected = asyncio.get_running_loop().create_future()

    async def accept(client):
        if connected.done():
            await client.close(1008, "Single desktop session")
            return
        connected.set_result(client)
        await client.wait_closed()

    # Start listening before Qt opens the WebSocket and begins sending audio.
    with TemporaryDirectory(prefix="fluentbridge-") as tmp, listener() as mic, listener() as system:
        files = [Path(tmp) / name for name in ("mic.wav", "system.wav")]
        inputs = [synthesize(path, phrase, i)
                  for i, (path, phrase) in enumerate(zip(files, expected))]
        async with serve(accept, HOST, 0, max_size=2048, close_timeout=2) as ws:
            options = [
                "--ws-port", str(ws.sockets[0].getsockname()[1]),
                "--mic-port", str(mic.getsockname()[1]), "--mic-wav", str(files[0]),
                "--system-port", str(system.getsockname()[1]), "--system-wav", str(files[1]),
            ]
            if args.check:
                options.append("--check")
            if args.screenshot:
                options.extend(["--screenshot", str(args.screenshot.resolve())])
            ui = await asyncio.create_subprocess_exec(str(APP), *options)

            async def process_audio():
                client = await connected
                actual = await asyncio.gather(
                    audio_ingestion_worker(mic, "Microphone", inputs[0], client),
                    audio_ingestion_worker(system, "System", inputs[1], client),
                )
                if tuple(actual) != expected:
                    raise RuntimeError(f"Unexpected speech recognition result {actual!r}")

            pipeline = asyncio.create_task(process_audio())
            exited = asyncio.create_task(ui.wait())
            try:
                async with asyncio.timeout(65):
                    await asyncio.wait([pipeline, exited], return_when=asyncio.FIRST_COMPLETED)
                    if not pipeline.done():
                        raise RuntimeError("Qt closed before translation completed.")
                    await pipeline
                    if args.check:
                        await exited
                # Leave the interactive window open for reading until the user closes it.
                if await exited:
                    raise RuntimeError(f"Qt exited with code {ui.returncode}.")
            finally:
                pipeline.cancel()
                await asyncio.gather(pipeline, return_exceptions=True)
                if ui.returncode is None:
                    ui.terminate()
                await ui.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true", help="Validate the Qt window offscreen and exit.")
    parser.add_argument("--scenario", choices=SCENARIOS, default="default")
    parser.add_argument("--screenshot", type=Path, help="Write the final Qt window to a new PNG.")
    args = parser.parse_args()
    if args.screenshot and (args.screenshot.suffix.lower() != ".png" or args.screenshot.exists()):
        parser.error("Use a new .png filename for --screenshot.")
    try:
        asyncio.run(run(args))
    except TimeoutError:
        sys.exit("FluentBridge timed out waiting for the local session.")
    except Exception as error:
        sys.exit(f"FluentBridge failed: {error}")


if __name__ == "__main__":
    main()
