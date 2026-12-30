#!/usr/bin/env python3
"""Compares our beat detection with osu! maps, which people timed by hand.

Usage: python3 scripts/beat_test.py <folder with .osz files in it>...
Needs CMake and ffmpeg. Writes docs/results/beat-test.md. The songs are never copied or changed.
"""
import bisect
import os
import statistics
import subprocess
import sys
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SAMPLE_RATE = 48_000
TEMPO_LIMIT = 0.01  # a tempo is right when it is within 1%
BEAT_LIMIT_MS = 45  # beats are right when the typical gap is inside our Great window
HALF_LIMIT_MS = 25  # stricter, because half beats are close together in a fast song
SONG_LIMIT = 0.9  # a whole song is right when this share of its beats is right


def read_osu(text):
    """Returns the song file name and the timing points, as (start_ms, beat_ms)."""
    version = int(text.split("osu file format v")[1].split()[0])
    offset = 24 if version < 5 else 0  # osu! plays the oldest charts this much later
    section, audio, points = "", "", []
    for line in map(str.strip, text.splitlines()):
        if line.startswith("["):
            section = line
        elif section == "[General]" and line.startswith("AudioFilename"):
            audio = line.split(":", 1)[1].strip()
        elif section == "[TimingPoints]" and line and not line.startswith("//"):
            values = line.split(",")
            sets_tempo = len(values) < 7 or values[6].strip() == "1"
            if sets_tempo and float(values[1]) > 0:
                points.append((float(values[0]) + offset, float(values[1])))
    return audio, sorted(points)


def all_beats(parts, end_ms):
    """Every beat of a song as (time_ms, bpm), from its parts as (start_ms, beat_ms)."""
    beats = []
    for i, (start, beat_ms) in enumerate(parts):
        stop = parts[i + 1][0] if i + 1 < len(parts) else end_ms
        # A tiny beat length is a visual trick in some maps, not a tempo.
        if beat_ms >= 60_000 / 1000:
            count = 0
            while start + count * beat_ms < stop - 1:
                beats.append((start + count * beat_ms, 60_000 / beat_ms))
                count += 1
    return beats


def main_tempo(parts, end_ms):
    """The BPM that covers the most time, and how many different ones there are."""
    time_at_tempo = {}
    for i, (start, beat_ms) in enumerate(parts):
        stop = parts[i + 1][0] if i + 1 < len(parts) else end_ms
        tempo = round(60_000 / beat_ms)  # 136.9 and 137.0 count as the same tempo
        spans = time_at_tempo.setdefault(tempo, {})
        spans[beat_ms] = spans.get(beat_ms, 0) + max(stop - start, 0)
    main = max(time_at_tempo.values(), key=lambda spans: sum(spans.values()))
    return 60_000 / max(main, key=main.get), len(time_at_tempo)


def check(program, pack):
    """One row of results for one .osz file."""
    with zipfile.ZipFile(pack) as files:
        names = files.namelist()
        charts = [read_osu(files.read(n).decode("utf-8-sig", "replace")) for n in names if n.lower().endswith(".osu")]
        audio, points = max(charts, key=lambda chart: len(chart[1]))
        wanted = audio.replace("\\", "/").lower()
        song = files.read(next(n for n in names if n.lower() == wanted))
    samples = subprocess.run(
        ["ffmpeg", "-v", "error", "-i", "pipe:0", "-map", "0:a:0", "-ac", "1", "-ar", str(SAMPLE_RATE), "-f", "f32le", "pipe:1"],
        input=song, stdout=subprocess.PIPE, check=True).stdout
    found = subprocess.run([program], input=samples, stdout=subprocess.PIPE, check=True).stdout
    ours = [(float(start), 60_000 / float(bpm)) for start, bpm in map(str.split, found.decode().splitlines())]
    length = len(samples) / 4 / SAMPLE_RATE * 1000
    human_bpm, tempos = main_tempo(points, length)
    row = dict(name=pack.stem, human=human_bpm, ours=0.0, tempos=tempos, parts=len(ours), tempo="wrong", gap=None, half_gap=None, share=0.0)
    if not ours:
        return row
    bpm = row["ours"] = main_tempo(ours, length)[0]

    def close(factor):
        return abs(bpm - human_bpm * factor) <= TEMPO_LIMIT * human_bpm * factor

    row["tempo"] = "right" if close(1) else "half or double" if close(0.5) or close(2) else "wrong"
    human, found = all_beats(points, length), all_beats(ours, length)
    times = [time for time, _ in found]
    if row["tempo"] == "right":  # beat positions mean nothing at another tempo
        row["gap"] = statistics.median(abs(times[nearest(times, beat)] - beat) for beat, _ in human)
        halves = sorted(times + [time + 30_000 / tempo for time, tempo in found])
        row["half_gap"] = statistics.median(abs(halves[nearest(halves, beat)] - beat) for beat, _ in human)

    # Beat by beat, so a song that changes speed has to be right everywhere.
    right = 0
    for beat, tempo in human:
        time, our_tempo = found[nearest(times, beat)]
        right += abs(time - beat) <= BEAT_LIMIT_MS and abs(our_tempo / tempo - 1) <= 2 * TEMPO_LIMIT
    row["share"] = right / len(human)
    return row


def nearest(times, time):
    """The place in the list of the one closest to `time`."""
    i = bisect.bisect(times, time)
    return min(range(max(i - 1, 0), min(i + 1, len(times))), key=lambda k: abs(times[k] - time))


def main():
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    packs = sorted(pack for folder in sys.argv[1:] for pack in Path(folder).rglob("*.osz"))
    if not packs:
        sys.exit("No .osz files in that folder")

    build = ROOT / "build-bench"
    subprocess.run(["cmake", "-S", ROOT, "-B", build, "-DCMAKE_BUILD_TYPE=Release"], check=True, stdout=subprocess.DEVNULL)
    subprocess.run(["cmake", "--build", build, "--target", "velaire_beat_check"], check=True, stdout=subprocess.DEVNULL)
    program = build / "velaire_beat_check"

    def attempt(pack):
        try:
            return check(program, pack)
        except Exception as error:  # one bad file must not stop the others
            print(f"Skipped {pack.name}: {error!r}", file=sys.stderr)

    with ThreadPoolExecutor(os.cpu_count()) as pool:
        rows = [row for row in pool.map(attempt, packs) if row]
    if not rows:
        sys.exit("No song could be checked")

    total = len(rows)
    right = sum(row["tempo"] == "right" for row in rows)
    double = sum(row["tempo"] == "half or double" for row in rows)
    placed = sum(row["gap"] is not None and row["gap"] <= BEAT_LIMIT_MS for row in rows)
    on_half = sum(row["half_gap"] is not None and row["half_gap"] <= HALF_LIMIT_MS for row in rows)
    whole = sum(row["share"] >= SONG_LIMIT for row in rows)
    changing = [row for row in rows if row["tempos"] > 1]
    changing_whole = sum(row["share"] >= SONG_LIMIT for row in changing)
    lines = [
        "# Beat detection against people",
        "",
        "Made by `python3 scripts/beat_test.py`. Don't edit it by hand.",
        "People timed these osu! maps by hand. We compare our beat detection with their timing.",
        "",
        f"- Songs: {total}, and {len(packs) - total} skipped because they could not be read",
        f"- Tempo right (within {TEMPO_LIMIT:.0%}): {right} of {total}",
        f"- Tempo exactly half or double: {double} of {total}",
        f"- Tempo and beats right (typical gap at most {BEAT_LIMIT_MS} ms): {placed} of {total}",
        f"- The same, but half a beat off is allowed (typical gap at most {HALF_LIMIT_MS} ms): {on_half} of {total}",
        f"- Right through the whole song (at least {SONG_LIMIT:.0%} of the beats): {whole} of {total}",
        f"- The same, for maps with more than one tempo: {changing_whole} of {len(changing)}",
        f"- Beats right, over all songs: {statistics.mean(row['share'] for row in rows):.0%}",
        "",
        "The gap is the median distance from a person's beat to our closest beat. BPM is the one that",
        "covers the most time. A beat is right when ours is within "
        f"{BEAT_LIMIT_MS} ms and the speed there is within {2 * TEMPO_LIMIT:.0%}.",
        "",
        "| Song | Person's BPM | Our BPM | Tempo | Gap (ms) | Beats right | Tempos in the map | Our parts |",
        "| --- | --- | --- | --- | --- | --- | --- | --- |",
    ]
    for row in rows:
        name = row["name"].replace("|", "/")
        gap = "" if row["gap"] is None else f"{row['gap']:.0f}"
        lines.append(f"| {name} | {row['human']:.2f} | {row['ours']:.2f} | {row['tempo']} | {gap} | {row['share']:.0%} | {row['tempos']} | {row['parts']} |")
    (ROOT / "docs" / "results").mkdir(parents=True, exist_ok=True)
    (ROOT / "docs" / "results" / "beat-test.md").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines))


if __name__ == "__main__":
    main()
