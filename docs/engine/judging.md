# Judging

**Job:** decide which note a key press belongs to, and how good it was.

**Code:** [`include/velaire/judge.hpp`](../../include/velaire/judge.hpp) · [`include/velaire/matcher.hpp`](../../include/velaire/matcher.hpp) · [`src/judge.cpp`](../../src/judge.cpp) · [`src/matcher.cpp`](../../src/matcher.cpp) · [`tests/matcher_test.cpp`](../../tests/matcher_test.cpp) · [`tests/hold_test.cpp`](../../tests/hold_test.cpp)

| Judgment | Press, early or late | Release of a hold |
| --- | --- | --- |
| Perfect | up to 20 ms | up to 30 ms |
| Great | up to 45 ms | up to 67.5 ms |
| Good | up to 90 ms | up to 135 ms |
| OK | up to 135 ms | up to 202.5 ms |

Every lane has its own list of notes and a bookmark at the oldest open one. The bookmark only
moves forward, so a whole song takes O(n).

```mermaid
flowchart TB
  A["Key pressed in a lane"] --> B["Miss every note more than<br>135 ms late, in all lanes"]
  B --> C{"Is the oldest note over 90 ms late,<br>and the next note closer?"}
  C -->|"yes"| D["Miss the oldest,<br>move the bookmark"]
  D --> C
  C -->|"no"| E{"Is a note<br>within 135 ms?"}
  E -->|"no"| F["Empty press,<br>counts as a Miss"]
  E -->|"yes"| G["Judge it and<br>move the bookmark"]
```

- Late notes are closed in all lanes first, because the combo depends on the order of hits and
  misses across lanes. Without this, the order would depend on when the page last drew a frame.
- A hold always gives two judgments, one for the press and one for the release. If the press is
  missed, both are a Miss.

## Hold notes

```mermaid
stateDiagram-v2
  [*] --> Waiting
  Waiting --> Held: pressed within 135 ms
  Waiting --> Missed: 135 ms too late, counts as 2 Misses
  Held --> Done: released, judged by timing
  Held --> Done: still held 202.5 ms after the end, Miss
  Missed --> [*]
  Done --> [*]
```

Letting go too early is a Miss, and the hold can't be picked up again.

[Back to the engine overview](README.md)
