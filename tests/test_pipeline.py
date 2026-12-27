"""Transport boundaries, genuine silence rejection and phrasebook behavior."""

import asyncio
import json
import socket
import unittest
from unittest.mock import AsyncMock

from backend.pipeline import (
    PACKET, broadcast_local_translation, listener, receive_audio, unpack,
)
from backend.speech import recognize, translate


class PacketTests(unittest.TestCase):
    def test_cpp_wire_shape_and_partial_packet(self):
        self.assertEqual(PACKET.size, 1038)
        self.assertEqual(unpack(PACKET.pack(5, 100, 2, b"abZZ"), 5), b"ab")
        self.assertEqual(unpack(PACKET.pack(6, 101, 0, b""), 6), b"")

    def test_invalid_packet(self):
        for bad in (bytes(1037), bytes(1039), PACKET.pack(1, 100, 2, b"ab"),
                    PACKET.pack(0, 100, 3, b"abc"), PACKET.pack(0, 100, 1026, b"")):
            with self.subTest(packet_size=len(bad)), self.assertRaises(ValueError):
                unpack(bad, 0)


class LoopbackTests(unittest.IsolatedAsyncioTestCase):
    async def test_modified_or_truncated_audio_is_not_transcribed(self):
        with listener() as receiver, socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as sender:
            for bad in (b"az", b""):
                with self.subTest(audio=bad):
                    sender.sendto(PACKET.pack(0, 0, len(bad), bad), receiver.getsockname())
                    if bad:
                        sender.sendto(PACKET.pack(1, 1, 0, b""), receiver.getsockname())
                    with self.assertRaisesRegex(ValueError, "differs"):
                        await asyncio.wait_for(receive_audio(receiver, b"ab"), 2)

    async def test_translation_contract(self):
        client = AsyncMock()
        await broadcast_local_translation(client, "thank you", "Merci…", False, "System")
        self.assertEqual(json.loads(client.send.await_args.args[0]), {
            "type": "translation", "original": "thank you", "translation": "Merci…",
            "source": "System", "is_final": False,
        })


class SpeechTests(unittest.TestCase):
    def test_real_recognizer_rejects_one_second_of_silence(self):
        with self.assertRaisesRegex(ValueError, "No confident match"):
            recognize(bytes(32_000))

    def test_phrasebook_requires_complete_final(self):
        self.assertEqual(translate("good morning", False), "Bonjour…")
        self.assertEqual(translate("good morning everyone", True), "Bonjour à tous")
        with self.assertRaises(ValueError):
            translate("good morning", True)
        with self.assertRaises(ValueError):
            translate("unlisted phrase", False)
