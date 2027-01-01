# The engine

The engine is plain C++20 with no dependencies. It does everything that has to be exact: time,
judging, score, replays, sound and beats. The website around it is TypeScript, and is not in this
repo.

```mermaid
flowchart LR
  page["Page<br>keys and drawing"] -->|"key times"| rules["Game engine, C++<br>clock, judging, score, replay"]
  page -->|"commands"| ring["Shared memory<br>song and ring buffer"]
  ring --> audio["Audio thread, C++<br>player and mixer"]
  audio --> speakers["Speakers"]
  page -->|"song samples"| beat["Worker, C++<br>beats and hits"]
  page -->|"replay file"| verify["Server, C++<br>plays the replay again"]
```

## The parts

| Page | Job |
| --- | --- |
| [Clock](clock.md) | Turns the time of a key press into a place in the song |
| [Player and mixer](player-and-mixer.md) | Fills the next block of sound before it is due |
| [Ring buffer](ring-buffer.md) | Sends commands to the audio thread without a lock |
| [Native audio on a Mac](native-audio.md) | Plays the same mixer without a browser, and measures the delay |
| [Judging](judging.md) | Decides which note a press belongs to, and how good it was |
| [Score](score.md) | Turns judgments into a number from 0 to 1,000,000 |
| [Replays](replays.md) | Saves a game and plays it again with the same result |
| [Beat detection](beat-detection.md) | Finds the tempo, the beats and where sounds start |
| [WebAssembly](webassembly.md) | Runs the same C++ in the browser and on the server |

Want to see them work together? Follow [one key press, start to finish](../walkthroughs/one-key-press.md).

## Rules the code follows

- The audio thread never allocates memory, takes a lock or prints.
- All game times are whole microseconds.
- Nothing in the engine reads a real clock or a random number. The caller passes every time in.
- `kRulesetVersion` goes up when the judgment windows, the matching or the score change.
