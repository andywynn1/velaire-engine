# Velaire

**A four-lane rhythm game that runs in your browser, with its own C++ engine.**

**[Play it at velaire.party](https://velaire.party)** · [Docs](docs/README.md) · [Engine](docs/engine/README.md) · [Changelog](CHANGELOG.md)

<!--
CLIP 1, the main one: 10 to 15 seconds of a busy chorus, with sound.
Easiest way: open this file on GitHub, click the pencil, and drag the .mp4 in here.
GitHub turns it into a link that plays on the page. Then delete this comment.
-->

I've always liked rhythm games, and the [Project-DJ-Engine](https://github.com/Rliop913/Project-DJ-Engine) docs made me want to build an engine of my own. I also wanted to make something that could help get my friends' music out there, so the official soundtrack is their original work.

## The game

- **Play the soundtrack.** Six official songs, each with an easy, a medium and a hard chart.
- **Bring your own music.** Drop in an `.mp3` or `.wav`. The engine finds the beat and the game makes the charts. It reads osu!mania packs too.
- **Compete.** Leaderboards, friends, and a new mix of three songs every week.
- **Make it yours.** Levels, achievements, themes and note skins.

<!--
SCREENSHOTS: put these three in a media/ folder, then remove the comment marks around the table.

| Song select | Gameplay | Results |
| --- | --- | --- |
| ![Song select](media/song-select.png) | ![Gameplay](media/gameplay.png) | ![Results](media/results.png) |
-->

<!--
CLIP 2, optional: importing a song and playing the chart it made. 15 to 20 seconds.
-->

## Under the hood

The parts that have to be exact are C++20, compiled to WebAssembly: timing, judging, scoring, replays, sound and beat detection. The rest of the site is TypeScript and Claude.

```mermaid
flowchart LR
  key["You press a key"] --> judge["Engine judges it<br>by when it happened"]
  judge --> sound["Audio thread<br>mixes the hitsound"]
  judge --> replay["Replay<br>saves the key press"]
  replay --> server["Server plays it again<br>with the same C++"]
  server --> board["Leaderboard"]
```

- **A slow frame can't change your score.** Every key press is judged by the time it happened.
- **The sound never waits.** Commands reach the audio thread through a lock-free ring buffer. The song and 16 hitsounds take 3.7 us to mix at p99, and the limit is 2,667 us.
- **It also runs without a browser.** On a Mac the same mixer plays straight through CoreAudio. Key press to speaker takes [21.9 ms](docs/engine/native-audio.md) instead of Chrome's 34.3 ms, by the times each one reports. The game itself still runs in the browser.
- **Scores are checked.** The server replays your key presses through the same engine and works out the score itself.
- **It finds the beat.** On 40 songs it had never seen, it got the BPM within 1% on 32, and at least 90% of the beats right on 27.

Measured on an Apple M2 Pro, with the mixing in WASM. The [benchmarks](docs/results/benchmarks.md) have the rest.

## Look around

| Folder | What is in it |
| --- | --- |
| [Walkthroughs](docs/README.md) | [One key press, start to finish](docs/walkthroughs/one-key-press.md) and [how it finds the beat](docs/walkthroughs/finding-the-beat.md) |
| [The game](docs/game/playing.md) | How to play, how songs become charts, and how online scores work |
| [The engine](docs/engine/README.md) | A page for each part |
| [Results](docs/results/benchmarks.md) | Benchmarks, browser numbers, and [what didn't work](docs/what-didnt-work.md) |
| [`src/`](src) and [`include/`](include/velaire) | The C++ code |
| [`tests/`](tests) | The tests, and [how it is tested](docs/testing.md) |

This repo has the engine and the docs. The code of the website and the server is private.

## Build it

You need CMake and a C++20 compiler.

```
cmake -S . -B build
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

[Getting started](docs/getting-started.md) has a first example, the WebAssembly build and the benchmarks.

## Soundtrack

The official songs are by two friends of mine, and are used with their permission. Funny enough I met them both from Football(MN, CA)..

- **[#jgoat](https://open.spotify.com/artist/0HSyeQH5oOIhGQ79Ajo1QW):** #basshead, #imu2, #weloveyoujgoat/interlude
- **[Saint Jordvn](https://open.spotify.com/artist/3IbKQ9hNVUNjmWmznSOjnO):** On One, No Attachments, Jaded

## Thanks

- [Project-DJ-Engine](https://github.com/Rliop913/Project-DJ-Engine), an open source C++ engine for DJ and rhythm games, for the idea. None of its code is in here.
- The people who time and share [osu!](https://osu.ppy.sh) maps. The beat detection is tested against their timing.
- [GoogleTest](https://github.com/google/googletest) and [Emscripten](https://emscripten.org).

## License

The code is under the [MIT license](LICENSE). The songs and the Velaire website are not part of it.
