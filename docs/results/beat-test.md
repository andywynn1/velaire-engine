# Beat detection against people

Made by `python3 scripts/beat_test.py`. Don't edit it by hand.
People timed these osu! maps by hand. We compare our beat detection with their timing.

- Songs: 40, and 0 skipped because they could not be read
- Tempo right (within 1%): 32 of 40
- Tempo exactly half or double: 6 of 40
- Tempo and beats right (typical gap at most 45 ms): 31 of 40
- The same, but half a beat off is allowed (typical gap at most 25 ms): 30 of 40
- Right through the whole song (at least 90% of the beats): 27 of 40
- The same, for maps with more than one tempo: 8 of 18
- Beats right, over all songs: 74%

The gap is the median distance from a person's beat to our closest beat. BPM is the one that
covers the most time. A beat is right when ours is within 45 ms and the speed there is within 2%.

| Song | Person's BPM | Our BPM | Tempo | Gap (ms) | Beats right | Tempos in the map | Our parts |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 1787093 LiSA - Rally Go Round (Sped Up Ver.) | 214.00 | 214.00 | right | 17 | 100% | 1 | 1 |
| 1913505 Mewhan - Karakuri Pierrot | 200.00 | 200.00 | right | 17 | 94% | 2 | 3 |
| 1973146 paraoka - kyrie | 140.00 | 140.00 | right | 25 | 78% | 5 | 2 |
| 2005179 Takamachi Walk - Lamento - Memory | 145.00 | 145.00 | right | 17 | 92% | 1 | 3 |
| 2179714 COIN - Talk Too Much (Cut Ver.) | 104.00 | 104.00 | right | 16 | 100% | 1 | 1 |
| 2222989 KEYGEN CHURCH - Tenebre Rosso Sangue | 176.00 | 176.00 | right | 21 | 94% | 22 | 5 |
| 2238661 aespa - Supernova (Cut Ver.) | 120.00 | 120.00 | right | 18 | 100% | 1 | 2 |
| 2242662 May_n - graphite_diamond | 195.00 | 195.00 | right | 19 | 98% | 14 | 3 |
| 2330826 Kendrick Lamar - Savior (feat. Baby Keem _ Sam Dew) | 95.00 | 95.00 | right | 31 | 100% | 1 | 4 |
| 2344364 Murasame Umbrella - how to break my happiness (feat. Hatsune Miku) | 200.00 | 200.00 | right | 16 | 100% | 1 | 1 |
| 2411153 Hebi. - Onward | 180.00 | 180.00 | right | 15 | 100% | 1 | 2 |
| 2442155 Halv - Akashic Hex | 200.00 | 200.00 | right | 15 | 91% | 7 | 4 |
| 2449655 Kano - Six Trillion Years and Overnight Story | 186.00 | 186.00 | right | 17 | 93% | 16 | 2 |
| 2475655 Lee Jin Ah - Target for Love (Ludicin_s Hardcore Bootleg) | 170.00 | 170.00 | right | 22 | 100% | 1 | 1 |
| 2480081 Okura Asuka - Prime number _Kimi to Deaeru Hi_ (TV Size) | 138.03 | 138.00 | right | 18 | 90% | 11 | 1 |
| 2480934 Sambomaster - Seishun Kyousoukyoku (TV Size) | 134.00 | 135.57 | wrong |  | 37% | 22 | 5 |
| 2489820 Sound Souler - Paradise | 126.00 | 126.00 | right | 23 | 100% | 1 | 2 |
| 2498286 9Lana - Propose | 84.00 | 168.00 | half or double |  | 0% | 3 | 1 |
| 2527737 Inori Minase - Starlight Museum | 141.00 | 141.00 | right | 21 | 83% | 41 | 2 |
| 2541751 wotoha - TESHiKANi | 175.00 | 175.00 | right | 7 | 100% | 1 | 1 |
| 2554292 My Chemical Romance - I Don_t Love You | 85.00 | 170.00 | half or double |  | 0% | 14 | 7 |
| 2554554 Mitsukiyo - Balloon Party (feat. _namirin) | 145.00 | 145.00 | right | 182 | 0% | 1 | 1 |
| 2562120 iKz feat. Kero - Tian Ling Ling Di Ling Ling | 155.00 | 155.00 | right | 14 | 100% | 1 | 1 |
| 2567003 KAF - Nihil (Game Ver.) | 196.00 | 196.00 | right | 21 | 100% | 1 | 1 |
| 2577371 Jeff Buckley - Grace | 64.00 | 192.00 | wrong |  | 0% | 11 | 3 |
| 2577790 Nakanoke no Itsutsugo - Gotoubun no Katachi | 158.00 | 158.00 | right | 17 | 100% | 1 | 1 |
| 2579675 EmoCosine - You_re My Princess | 87.50 | 175.01 | half or double |  | 0% | 1 | 1 |
| 2583923 Sydosys - Radium | 270.00 | 135.00 | half or double |  | 20% | 32 | 4 |
| 2595290 Camellia - Luin of Celtchar | 153.00 | 153.00 | right | 13 | 100% | 1 | 1 |
| 2596710 kuro - Mare Aeterna | 190.00 | 190.00 | right | 21 | 69% | 5 | 7 |
| 2600385 log() - MORETHANJUSTHYPERTRANCE | 185.00 | 185.00 | right | 20 | 100% | 2 | 1 |
| 2603242 glass beach - cold weather | 155.00 | 154.79 | right | 36 | 47% | 12 | 6 |
| 2609743 Laur - Executioner | 270.00 | 135.00 | half or double |  | 0% | 10 | 1 |
| 2610353 Maroon 5 - Wake Up Call | 82.00 | 164.00 | half or double |  | 0% | 1 | 1 |
| 2620202 mary - Alice in Reitouko | 176.00 | 176.00 | right | 14 | 93% | 3 | 3 |
| 2640865 Trial _ Error - MYxFLAVORxDAYS_ feat. GUMI (Short Ver.) | 176.00 | 176.05 | right | 15 | 100% | 1 | 1 |
| 2652168 Sano Hiroaki feat. Tatsumi Megumi - Victory_ (Long Ver.) | 177.00 | 177.00 | right | 21 | 100% | 1 | 2 |
| 2654135 Iris (CV_ Yuko Natsuyoshi) - Tell Me You_re Back | 156.00 | 156.00 | right | 15 | 100% | 1 | 1 |
| 2658336 USAO - Punish | 210.00 | 210.00 | right | 16 | 100% | 1 | 1 |
| 2659805 Imy - Discorded | 200.00 | 200.00 | right | 11 | 100% | 1 | 2 |
