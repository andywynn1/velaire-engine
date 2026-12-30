# Score

**Job:** turn judgments into a number from 0 to 1,000,000.

**Code:** [`include/velaire/score.hpp`](../../include/velaire/score.hpp) · [`src/score.cpp`](../../src/score.cpp) · [`tests/score_test.cpp`](../../tests/score_test.cpp)

Perfect is worth 100, Great 80, Good 40, OK 20 and Miss 0.

Score = 1,000,000 x (80% accuracy + 20% streak bonus). The bonus of a hit grows with the combo
and is full from 100 in a row. A Miss sets the combo back to zero.

Example: Perfect, Great, Miss, Perfect.

- Accuracy: (100 + 80 + 0 + 100) out of 400 = 70%.
- Streak: each hit times the combo after it is 100 x 1 + 80 x 2 + 0 + 100 x 1 = 360. A perfect
  game gets 100 x (1 + 2 + 3 + 4) = 1,000. So 36%.
- Score: 80% of 70% plus 20% of 36% = 63.2%, which is 632,000.

It keeps running sums, so each hit costs the same however long the song is. Everything is whole
numbers, so the page and the server always agree.

[Back to the engine overview](README.md)
