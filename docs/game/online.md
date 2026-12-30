# Online scores

With an account you get leaderboards, friends, and a weekly mix of three songs that is the same for
everyone. The game also works without one.

## How a score gets online

The page never sends just a score. It sends the replay, which is the list of your key presses.

```mermaid
sequenceDiagram
  participant P as Page
  participant S as Server
  participant E as Engine, on the server
  P->>S: the replay file
  S->>E: the chart's notes and the replay
  E->>E: check the file, play every key again
  E-->>S: score, accuracy, longest combo
  S-->>P: your result
```

The server runs the same C++ as your browser, so both get the same score. Changing the score inside
the file does nothing, because the server never uses it.

## What this can't stop

Someone could write a fake replay with perfect key times. The server shows that a score fits the key
presses. It can't show that a person pressed them.

The [replay page](../engine/replays.md) has the file format.
