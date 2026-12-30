# What didn't work

Not every idea made the game better. These are the ones worth writing down.

## C++ did not make it faster

C++ sounded like the faster choice, so I compared it with a plain web version. TypeScript judged a key
about 30% faster, and hitsound delay was a tie. The [numbers are here](results/browser-numbers.md).

I still use the C++. The page, the server and the tests share one set of rules, and I wanted to learn
how real-time audio code works. Next time I would measure before building.

## Copying the song on the audio thread

The first version copied the whole song into C++ memory on the audio thread. With a 4 minute
song, that caused 16 audio dropouts while loading. Nothing was playing yet, so you couldn't hear them.

Moving the song into [shared memory](engine/webassembly.md#shared-memory) fixed it. The page does the
copy now, and the count went to 0. The ring buffer did not make hitsounds faster than normal messages.

## Letting the frame rate touch the combo

Late notes used to be missed when a frame was drawn, one lane at a time. So the order of a hit and a
miss in two lanes depended on the frame rate, and with it your longest combo. A replay could have
ended differently from the game it came from.

Now every press first closes the late notes in all lanes. `replay_test.cpp` plays the same game at
different frame rates and checks that the result is the same.

## Beat detection

- **Pulling the BPM toward 70 to 180.** Most songs are in that range, so it sounded smart. On 70 songs it
  made more of them wrong, because 19 of them are faster than 180.
- **Following every beat on its own** in songs that keep changing speed. It was worse than fixed parts on
  20 of 22 songs. Those stretches get a low `sure` number instead.
- **One rough guess, then a closer look.** If the rough guess is wrong, looking closer can't fix it. The
  code keeps up to 16 speeds now and lets the walk through the song choose.
- **Telling half from double speed.** This is still the most common mistake: 6 of 40 songs.

## Making charts

- **Beating an even beat.** On timing alone, the charts are not closer to human charts than evenly spaced
  notes are. Its chords and long notes do land where people put them more often than chance.
- **Using how long a sound rings to place long notes.** It predicted nothing. Long notes end on the next
  press now.
