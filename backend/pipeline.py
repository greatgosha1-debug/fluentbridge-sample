"""Loopback transport and per-source FluentBridge transcription dispatch."""

import asyncio
import json
import socket
import struct

from .speech import recognize, translate

HOST = "127.0.0.1"
PACKET = struct.Struct("<IQH1024s")


def unpack(data: bytes, expected_sequence: int) -> bytes:
    """Decode the packed C++ AudioFramePacket, trimming the fixed-size padding."""
    if len(data) != PACKET.size:
        raise ValueError(f"Expected {PACKET.size} bytes, got {len(data)}.")
    seq, _timestamp, size, audio = PACKET.unpack(data)
    if seq != expected_sequence:
        raise ValueError(f"Expected sequence {expected_sequence}, got {seq}.")
    if size > len(audio) or size % 2:
        raise ValueError(f"Invalid PCM payload length {size}.")
    return audio[:size]


def listener() -> socket.socket:
    sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
    sock.bind((HOST, 0))
    sock.setblocking(False)
    return sock


async def receive_audio(sock: socket.socket, expected_pcm: bytes) -> bytes:
    """Require a complete in-order reproduction of this run's synthetic audio."""
    audio = bytearray()
    loop = asyncio.get_running_loop()
    for sequence in range(len(expected_pcm) // 2 + 1):
        data, _ = await loop.sock_recvfrom(sock, 2048)
        chunk = unpack(data, sequence)
        if not chunk:
            if not audio or audio != expected_pcm:
                raise ValueError("Received audio differs from the synthetic input.")
            return bytes(audio)
        audio.extend(chunk)
        if len(audio) > len(expected_pcm):
            raise ValueError("Too many PCM bytes.")
    raise ValueError("Missing end of audio.")


async def broadcast_local_translation(client, original_text, translated_text, is_final, audio_source):
    """Keep the FluentBridge translation event contract for the single local Qt client."""
    payload = {
        "type": "translation",
        "original": original_text,
        "translation": translated_text,
        "is_final": is_final,
        "source": audio_source,
    }
    await client.send(json.dumps(payload, ensure_ascii=False))


async def audio_ingestion_worker(sock, source, expected_pcm, client):
    """Each port has independent framing, speech recognition and result dispatch."""
    audio = await receive_audio(sock, expected_pcm)
    results = await asyncio.to_thread(recognize, audio)
    for text, final in results:
        await broadcast_local_translation(client, text, translate(text, final), final, source)
        if not final:
            # Recognition on a short buffered WAV is fast. Give each update time to render.
            await asyncio.sleep(0.35)
    return results[-1][0]
