# Changelog

Every version of the game, newest first. **Game** is the website, and its code is private. **Engine** is the C++ in this repo. Most updates only change the game.

## Next version

**Engine**
- The ring buffer passes 5.3x as many commands a second, because each side remembers the other side's counter.
- A new FFT with SIMD is 9.7x faster natively and 19x faster in WebAssembly. The beats and charts it leads to are the same.
- A fuzzer feeds broken replay files to the replay code. It found one bug, and note times more than a day from the song start are refused now.

## 1.0.4 (December 30, 2026)

**Game**
- There is an [about page](https://velaire.party/about) on how to play. The credits link to it.
- Links to the game show a preview card with a picture.
- Search engines get a proper title and description.

**Engine**
- No changes.

## 1.0.3 (December 30, 2026)

**Game**
- Notes fall at their original speed again. The taller lanes in 1.0.2 had made them about 25% faster.
- A run in the weekly mix now also counts on the song's own leaderboard.
- Leaderboard titles say which difficulty they are for.
- The note about permission when you share a song is shorter.

**Engine**
- No changes.

## 1.0.2 (December 30, 2026)

**Game**
- The lanes are taller. The card with the current song moved to the left side to make room.
- You can link Google to your account from your profile.

**Engine**
- No changes.

## 1.0.1 (December 30, 2026)

**Game**
- The Recommended order on song select now goes by plays, likes and a bit of luck.
- The credits link to this repo.

**Engine**
- No changes.

## 1.0.0 (December 30, 2026)

The first public version, on [velaire.party](https://velaire.party).

**Game**
- Six official songs by #jgoat and Saint Jordvn, each with an easy, a medium and a hard chart.
- Import an `.mp3` or `.wav` and the game makes the charts, or bring an osu!mania pack.
- Leaderboards, friends and a weekly mix of three songs.
- Levels, achievements, themes and note skins.

**Engine**
- Timing, judging, hold notes, scoring and replays.
- An audio mixer with a lock-free ring buffer.
- Beat detection that follows tempo changes.
