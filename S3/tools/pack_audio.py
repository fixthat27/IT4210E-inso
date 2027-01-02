"""Pack local PCM WAVs for the S3 inso_audio partition. No external modules."""
import argparse
from pathlib import Path
import struct
import wave

LIMIT = 0xC00000
RATE = 16000


def pack(paths, hit=None):
    if len(paths) != 2:
        raise ValueError("expected two track slots")
    data = bytearray(b"INSOPCM1" + bytes(16))
    if hit is not None:
        data = bytearray(b"INSOPCM2" + bytes(24))
        paths = [*paths, hit]
    for index, path in enumerate(paths):
        if path is None:
            continue
        with wave.open(str(path), "rb") as wav:
            if (wav.getnchannels(), wav.getsampwidth(), wav.getframerate(),
                    wav.getcomptype()) != (1, 2, RATE, "NONE"):
                raise ValueError(f"{path}: need mono PCM signed 16-bit LE at {RATE} Hz")
            count = wav.getnframes()
            if not count or len(data) + count * 2 > LIMIT:
                raise ValueError(f"{path}: empty or exceeds 12 MiB audio partition")
            pcm = wav.readframes(count)
            if len(pcm) != count * 2:
                raise ValueError(f"{path}: truncated WAV")
            struct.pack_into("<II", data, 8 + index * 8, len(data), count)
            data.extend(pcm)
    return data


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--track0", type=Path)
    parser.add_argument("--track1", type=Path)
    parser.add_argument("--hit", type=Path, help="optional mono PCM hit WAV")
    parser.add_argument("-o", "--output", type=Path, default=Path("S3/build/inso_audio.bin"))
    args = parser.parse_args()
    tracks = (args.track0, args.track1)
    if not any(tracks):
        parser.error("supply --track0 and/or --track1")
    if args.output.suffix.lower() != ".bin":
        parser.error("output must be a .bin file")
    try:
        data = pack(tracks, args.hit)
        args.output.parent.mkdir(parents=True, exist_ok=True)
        args.output.write_bytes(data)
    except (OSError, EOFError, ValueError, wave.Error) as exc:
        parser.error(str(exc))
    print(f"{args.output}: {len(data)} bytes, S3 offset 0x400000")


if __name__ == "__main__":
    main()
