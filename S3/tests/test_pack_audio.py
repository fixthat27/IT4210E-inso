"""Run from the repository root with python -B S3/tests/test_pack_audio.py."""
import struct
import sys
import tempfile
import unittest
import wave
from pathlib import Path
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import pack_audio


class AudioImage(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.wav = Path(folder.name) / "input.wav"
        self.pcm = struct.pack("<hhh", -32768, 0, 32767)
        self.write_wav()

    def write_wav(self, rate=16000, channels=1):
        with wave.open(str(self.wav), "wb") as output:
            output.setparams((channels, 2, rate, 0, "NONE", "NONE"))
            output.writeframes(self.pcm * channels)

    def test_offsets(self):
        image = pack_audio.pack([self.wav, self.wav])
        self.assertEqual(struct.unpack_from("<8sIIII", image), (b"INSOPCM1", 24, 3, 30, 3))
        self.assertEqual(image[24:], self.pcm * 2)
        image = pack_audio.pack([None, self.wav])
        self.assertEqual(struct.unpack_from("<IIII", image, 8), (0, 0, 24, 3))

    def test_hit(self):
        image = pack_audio.pack([self.wav, self.wav], self.wav)
        self.assertEqual(struct.unpack_from("<8sIIIIII", image),
                         (b"INSOPCM2", 32, 3, 38, 3, 44, 3))
        self.assertEqual(image[32:], self.pcm * 3)

    def test_capacity(self):
        with patch.object(pack_audio, "LIMIT", 30):
            self.assertEqual(len(pack_audio.pack([self.wav, None])), 30)
            with self.assertRaises(ValueError):
                pack_audio.pack([self.wav, self.wav])

    def test_invalid(self):
        self.wav.write_bytes(self.wav.read_bytes()[:-2])
        with self.assertRaises(ValueError):
            pack_audio.pack([self.wav, None])
        for rate, channels in ((44100, 1), (16000, 2)):
            self.write_wav(rate, channels)
            with self.assertRaises(ValueError):
                pack_audio.pack([None, self.wav])


if __name__ == "__main__":
    unittest.main()
