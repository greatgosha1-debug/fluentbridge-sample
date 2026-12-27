"""Generate speech fixtures and recognize a bounded utterance with Windows Speech."""

from pathlib import Path
import wave

import clr

# Resolve the Windows .NET Framework assembly, without a downloaded speech model.
clr.AddReference(
    "System.Speech, Version=4.0.0.0, Culture=neutral, PublicKeyToken=31bf3856ad364e35"
)
from System import Array, Byte, String
from System.Globalization import CultureInfo
from System.IO import MemoryStream
from System.Speech.AudioFormat import AudioBitsPerSample, AudioChannel, SpeechAudioFormatInfo
from System.Speech.Recognition import Choices, Grammar, GrammarBuilder, SpeechRecognitionEngine
from System.Speech.Synthesis import SpeechSynthesizer

RATE = 16_000
FORMAT = SpeechAudioFormatInfo(RATE, AudioBitsPerSample.Sixteen, AudioChannel.Mono)

# The recognizer gets every complete phrase, never the source or the expected answer.
PHRASES = {
    "good morning everyone": "Bonjour à tous",
    "welcome to the meeting": "Bienvenue à la réunion",
    "thank you very much": "Merci beaucoup",
    "have a nice day": "Bonne journée",
}
PREFIXES = {
    "good": "Bon…", "good morning": "Bonjour…",
    "welcome": "Bienvenue…", "welcome to": "Bienvenue à…",
    "welcome to the": "Bienvenue à la…",
    "thank": "Merci…", "thank you": "Merci…", "thank you very": "Merci beaucoup…",
    "have": "Passez…", "have a": "Passez une…", "have a nice": "Passez une bonne…",
}


def synthesize(path: Path, phrase: str, voice_index: int) -> bytes:
    """Save 16 kHz mono PCM without selecting any recording or playback device."""
    if phrase not in PHRASES:
        raise ValueError("Choose a phrase in the sample grammar.")
    synth = SpeechSynthesizer()
    stream = MemoryStream()
    try:
        voices = sorted(v.VoiceInfo.Name for v in synth.GetInstalledVoices()
                        if v.Enabled and v.VoiceInfo.Culture.Name == "en-US")
        if not voices:
            raise RuntimeError("Install a Windows desktop en-US speech voice.")
        synth.SelectVoice(voices[voice_index % len(voices)])
        synth.SetOutputToAudioStream(stream, FORMAT)
        synth.Speak(phrase)
        synth.SetOutputToNull()
        pcm = bytes(stream.ToArray())
    finally:
        synth.Dispose()
        stream.Dispose()
    with wave.open(str(path), "wb") as wav:
        wav.setparams((1, 2, RATE, 0, "NONE", ""))
        wav.writeframes(pcm)
    return pcm


def recognize(pcm: bytes) -> list[tuple[str, bool]]:
    """Return actual SpeechHypothesized events followed by a recognized final."""
    if not pcm or len(pcm) % 2:
        raise ValueError("Expected complete 16-bit PCM samples.")
    grammar = GrammarBuilder()
    grammar.Culture = CultureInfo("en-US")
    grammar.Append(Choices(Array[String](list(PHRASES))))
    engine = SpeechRecognitionEngine(grammar.Culture)
    stream = MemoryStream(Array[Byte](pcm))
    results = []

    def on_hypothesis(_sender, event):
        text = event.Result.Text.strip().lower()
        if text and (not results or text != results[-1][0]):
            results.append((text, False))

    engine.SpeechHypothesized += on_hypothesis
    try:
        engine.LoadGrammar(Grammar(grammar))
        engine.SetInputToAudioStream(stream, FORMAT)
        final = engine.Recognize()
        if not final or final.Confidence < 0.5:
            raise ValueError("No confident match in the sample grammar.")
        results.append((final.Text.strip().lower(), True))
        return results
    finally:
        engine.SpeechHypothesized -= on_hypothesis
        engine.Dispose()
        stream.Dispose()


def translate(text: str, is_final: bool) -> str:
    """Translate only recognized phrases and known partial phrases."""
    if text in PHRASES:
        return PHRASES[text]
    if not is_final and text in PREFIXES:
        return PREFIXES[text]
    raise ValueError(f"Outside the English-to-French phrasebook: {text!r}")
