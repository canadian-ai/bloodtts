# Benchmark results

> **Stand-in engine.** These rows time the tone generator, not a speech model. They say nothing about
> NeuTTS's speed or quality. The only meaningful figure is the binding's cost in milliseconds per call.

- engine: stub
- machine: Intel(R) Xeon(R) Processor @ 2.30GHz, 2 logical cores, virtualised: yes
- runs: 21

| impl | lang | threads | passes | failed | open ms | cold first audio ms | warm first audio p50 / p95 ms | warm RTF p50 / p95 | peak RSS MB | caption tail s |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| bloodtts | en | 1 | 21 | 0 | 0.0 | 1.42 | 1.31 / 1.37 | 0.0002 / 0.0002 | 6.6 | 0.520 |
| bloodtts | en | 2 | 21 | 0 | 0.1 | 1.53 | 1.31 / 1.36 | 0.0002 / 0.0002 | 6.6 | 0.520 |
| bloodtts | fr | 1 | 21 | 0 | 0.1 | 1.87 | 1.81 / 2.07 | 0.0002 / 0.0003 | 7.4 | 0.520 |
| bloodtts | fr | 2 | 21 | 0 | 0.1 | 2.14 | 1.79 / 1.85 | 0.0002 / 0.0002 | 7.3 | 0.520 |
| c | en | 1 | 21 | 0 | 0.0 | 1.51 | 1.27 / 1.34 | 0.0002 / 0.0002 | 3.4 | 0.520 |
| c | en | 2 | 21 | 0 | 0.0 | 1.38 | 1.28 / 1.35 | 0.0002 / 0.0002 | 3.3 | 0.520 |
| c | fr | 1 | 21 | 0 | 0.0 | 1.82 | 1.72 / 1.76 | 0.0002 / 0.0002 | 3.8 | 0.520 |
| c | fr | 2 | 21 | 0 | 0.0 | 1.90 | 1.72 / 1.82 | 0.0002 / 0.0002 | 3.7 | 0.520 |

## BloodTTS over upstream C (warm median wall time per pass)

| lang | threads | C ms | BloodTTS ms | extra ms | overhead % | extra ms per second of audio |
| --- | --- | --- | --- | --- | --- | --- |
| en | 1 | 1.272 | 1.622 | 0.349 | 27.4 | 0.050 |
| en | 2 | 1.279 | 1.633 | 0.355 | 27.7 | 0.051 |
| fr | 1 | 1.720 | 2.249 | 0.529 | 30.8 | 0.060 |
| fr | 2 | 1.720 | 2.167 | 0.446 | 25.9 | 0.051 |

With the stand-in engine the C baseline is a few milliseconds, so the percentage is not the figure the 5% target
is about. Read the extra milliseconds: that is what the bindings add to a real call, whatever the model costs.

Caption tail: the largest gap between the end of the last word and the end of the audio. Word times and audio
come from the same calls, so there is no drift to accumulate; this shows trailing silence only.
