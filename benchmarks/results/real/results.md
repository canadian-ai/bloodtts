# Benchmark results

- engine: real
- machine: AMD Ryzen 7 4800H with Radeon Graphics, 16 logical cores, virtualised: yes
- runs: 21

| impl | lang | threads | passes | failed | open ms | cold first audio ms | warm first audio p50 / p95 ms | warm RTF p50 / p95 | peak RSS MB | caption tail s |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| bloodtts | en | 1 | 21 | 0 | 314.9 | 170.14 | 82.49 / 89.61 | 0.2108 / 0.2164 | 218.4 | 0.060 |
| bloodtts | en | 4 | 21 | 0 | 314.0 | 96.12 | 40.26 / 43.89 | 0.1208 / 0.1432 | 218.4 | 0.060 |
| bloodtts | en | 8 | 21 | 0 | 335.6 | 60.36 | 34.74 / 40.55 | 0.1118 / 0.1376 | 219.5 | 0.060 |
| bloodtts | fr | 1 | 21 | 0 | 225.7 | 273.04 | 121.68 / 159.78 | 0.2324 / 0.2943 | 220.6 | 0.060 |
| bloodtts | fr | 4 | 21 | 0 | 266.1 | 110.52 | 53.29 / 58.45 | 0.1086 / 0.1203 | 221.2 | 0.060 |
| bloodtts | fr | 8 | 21 | 0 | 248.9 | 98.34 | 45.10 / 48.40 | 0.1092 / 0.1192 | 221.3 | 0.060 |
| c | en | 1 | 21 | 0 | 319.9 | 178.48 | 82.92 / 92.44 | 0.2108 / 0.2627 | 215.1 | 0.060 |
| c | en | 4 | 21 | 0 | 329.2 | 74.41 | 40.86 / 46.98 | 0.1263 / 0.1528 | 215.7 | 0.060 |
| c | en | 8 | 21 | 0 | 326.9 | 67.60 | 35.43 / 40.33 | 0.1135 / 0.1220 | 216.3 | 0.060 |
| c | fr | 1 | 21 | 0 | 245.5 | 262.64 | 112.28 / 115.53 | 0.1995 / 0.2081 | 215.9 | 0.060 |
| c | fr | 4 | 21 | 0 | 237.4 | 138.93 | 52.41 / 70.04 | 0.1131 / 0.1259 | 217.2 | 0.060 |
| c | fr | 8 | 21 | 0 | 234.4 | 109.79 | 45.67 / 50.59 | 0.1066 / 0.1218 | 217.1 | 0.060 |

## BloodTTS over upstream C (warm median wall time per pass)

| lang | threads | C ms | BloodTTS ms | extra ms | overhead % | extra ms per second of audio |
| --- | --- | --- | --- | --- | --- | --- |
| en | 1 | 965.669 | 965.929 | 0.260 | 0.0 | 0.057 |
| en | 4 | 578.524 | 553.743 | -24.782 | -4.3 | -5.411 |
| en | 8 | 519.633 | 512.544 | -7.089 | -1.4 | -1.548 |
| fr | 1 | 1240.644 | 1445.871 | 205.227 | 16.5 | 32.995 |
| fr | 4 | 703.499 | 675.817 | -27.682 | -3.9 | -4.450 |
| fr | 8 | 663.004 | 679.968 | 16.964 | 2.6 | 2.727 |

Caption tail: the largest gap between the end of the last word and the end of the audio. Word times and audio
come from the same calls, so there is no drift to accumulate; this shows trailing silence only.
