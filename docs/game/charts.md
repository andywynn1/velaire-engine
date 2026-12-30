# Charts and importing songs

A chart is the list of notes for a song. You can play the official songs, or bring your own.

| You have | What happens |
| --- | --- |
| An `.mp3` or `.wav` | The game makes the charts. You pick one to three levels. |
| An `.osz` from osu! | The game reads the 4-lane osu!mania charts inside it. |

Imports stay in your browser unless you choose to share them.

## From a song to a chart

```mermaid
flowchart LR
  A["Your song"] --> B["The browser<br>decodes it"]
  B --> C["Beat detection, C++<br>beats and hits"]
  C --> D["Chart maker, TypeScript<br>notes and lanes"]
  D --> E["A chart for<br>each level"]
```

1. The engine [finds the beats and the hits](../walkthroughs/finding-the-beat.md).
2. The chart maker picks which hits become notes. Every note is on a real sound. That is why a calm
   song can't become a very hard chart.
3. It picks the lanes by looking at what is comfortable for your fingers.
4. It adjusts the number of notes until the chart has the level you asked for.

Where the engine isn't sure of the beat, the notes follow the sounds and not the grid.

If the beat is wrong anyway, press **Fix the beat** on the song's page. The game makes the charts
again with your beat.

The chart maker is part of the website, so its code is not in this repo.
