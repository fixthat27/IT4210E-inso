"""Convert two local .osz archives or audio files to an Inso S3 flash image."""
import argparse
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import tempfile
import zipfile

from pack_audio import LIMIT, RATE, pack

BUILD = Path(__file__).resolve().parents[1] / "build"
TRACKS = (("18260", "65390"), ("2651862", "5995447"))
AUDIO = {".mp3", ".ogg", ".wav", ".flac", ".m4a", ".aac", ".opus"}


def read_chart(archive, entry):
    """Read just the metadata preceding [HitObjects]. Older charts may lack IDs."""
    with archive.open(entry) as handle:
        text = handle.read(1024 * 1024).decode("utf-8-sig", errors="replace")
    fields = {}
    for line in text.splitlines():
        if line.strip() == "[HitObjects]":
            break
        key, sep, value = line.partition(":")
        if sep and key.strip() in ("BeatmapID", "BeatmapSetID", "AudioFilename"):
            fields[key.strip()] = value.strip().strip('"')
    return fields


def archive_audio(path, folder, set_id, chart_id):
    with zipfile.ZipFile(path) as archive:
        choices, fallback = set(), set()
        members = {}
        for entry in archive.infolist():
            name = PurePosixPath(entry.filename.replace("\\", "/"))
            members[str(name).casefold()] = entry
            if name.suffix.lower() != ".osu":
                continue
            chart = read_chart(archive, entry)
            if chart.get("BeatmapSetID") not in (None, "", "-1", "0", set_id):
                continue
            audio = chart.get("AudioFilename", "").replace("\\", "/")
            if not audio:
                continue
            key = str(name.parent / audio).casefold()
            if chart.get("BeatmapID") == chart_id:
                choices.add(key)
            elif chart.get("BeatmapID") in (None, "", "-1", "0"):
                fallback.add(key)
        choices = choices or fallback
        if len(choices) != 1 or not choices.issubset(members):
            raise ValueError(f"{path}: cannot identify audio for {chart_id}. "
                             "Check archive order or supply the audio file directly.")
        entry = members[choices.pop()]
        suffix = Path(entry.filename).suffix.lower()
        if suffix not in AUDIO or entry.file_size > 128 * 1024 * 1024:
            raise ValueError(f"{path}: invalid or oversized audio member")
        # Never use archive member paths as local filenames.
        source = folder / (chart_id + suffix)
        with archive.open(entry) as stream, source.open("wb") as dest:
            shutil.copyfileobj(stream, dest)
        print(f"  {path.name} -> {entry.filename}")
        return source


def prepare(paths, output, hit=None):
    with tempfile.TemporaryDirectory() as tmp:
        folder = Path(tmp)
        tracks = []
        for index, (source, (set_id, chart_id)) in enumerate(zip(paths, TRACKS)):
            print(f"Track {index} (beatmap {chart_id}): {source}")
            if not source.is_file():
                raise FileNotFoundError(source)
            if source.suffix.lower() == ".osz":
                source = archive_audio(source, folder, set_id, chart_id)
            elif source.suffix.lower() not in AUDIO:
                raise ValueError(f"{source}: expected .osz or audio file")
            wav = folder / f"track{index}.wav"
            subprocess.run([
                "ffmpeg", "-nostdin", "-v", "error", "-xerror",
                "-protocol_whitelist", "file", "-format_whitelist", "mp3,ogg,wav,flac,aac,mov",
                "-i", str(source.resolve()), "-map", "0:a:0", "-ac", "1", "-ar", str(RATE),
                "-c:a", "pcm_s16le", "-fs", str(LIMIT + 4096), str(wav)
            ], check=True)
            tracks.append(wav)
        hit_wav = None
        if hit is not None:
            if not hit.is_file():
                raise FileNotFoundError(hit)
            hit_wav = folder / "hit.wav"
            subprocess.run([
                "ffmpeg", "-nostdin", "-v", "error", "-xerror",
                "-protocol_whitelist", "file", "-format_whitelist", "wav,ogg,mp3,flac",
                "-i", str(hit.resolve()), "-map", "0:a:0", "-ac", "1", "-ar", str(RATE),
                "-c:a", "pcm_s16le", "-fs", str(LIMIT + 4096), str(hit_wav)
            ], check=True)
            print(f"Hit: {hit}")
        image = pack(tracks, hit_wav)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(image)
    print(f"Ready: {output} ({len(image)} bytes). No device was written.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for index, (set_id, chart_id) in enumerate(TRACKS):
        parser.add_argument(f"track{index}", type=Path, nargs="?",
                            default=BUILD / f"{set_id}.osz",
                            help=f"Local source for beatmap {chart_id} (default: S3/build/{set_id}.osz)")
    parser.add_argument("--hit", type=Path, help="local hitsound, e.g. normal-hitnormal.wav")
    args = parser.parse_args()
    if not shutil.which("ffmpeg"):
        parser.error("FFmpeg is required on PATH")
    try:
        prepare([args.track0, args.track1], BUILD / "inso_audio.bin", args.hit)
    except (OSError, ValueError, RuntimeError, zipfile.BadZipFile, subprocess.CalledProcessError) as exc:
        parser.error(str(exc))


if __name__ == "__main__":
    main()
