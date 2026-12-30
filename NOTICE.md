# Notices

BloodTTS is © 2026 Canadian AI Solutions Inc., under the MIT licence ([LICENSE](LICENSE)). This repository contains
**no** third-party source, weights or voices.
It builds and links the projects below from their own repositories at pinned commits
([`pins/pins.lock.json`](pins/pins.lock.json)); each keeps its own licence.

| Project | Licence | Used for |
| --- | --- | --- |
| [NeuTTS](https://github.com/neuphonic/neutts) runtime and NeuTTS Mini 1, © 2025–2026 Neuphonic Limited | NeuTTS Open License v1.1. Commercial use is licensed only for legal entities under US$1M annual revenue. | speech engine, linked unmodified |
| [Blood](https://github.com/anomalyco/blood), © 2026 Anomaly | MIT | language of the bindings |
| [Bloodshot](https://github.com/anomalyco/bloodshot), © 2026 Anomaly | MIT | film compiler |

Any binary that contains `libneutts`, and any copy of the model files, must travel with NeuTTS's `LICENSE`,
`THIRD_PARTY_NOTICES.md`, `runtime/THIRD_PARTY_NOTICES.md` and `runtime/licenses/` from the pinned commit.
Those cover ggml, llama.cpp, SentencePiece, Arm Optimized Routines, ICU, jieba, pypinyin and Qwen3-TTS.

Stock voices, if used, need credit: FLEURS (Google, CC BY 4.0) with FLoRes transcripts (Meta, CC BY-SA 4.0),
VCTK Corpus 0.92 (University of Edinburgh, CC BY 4.0), Mozilla Common Voice (CC0 1.0).

`stub/neutts_stub.c` is BloodTTS's own stand-in for the engine: it makes tones and contains no Neuphonic code. The
files in `fixtures/stub/` are tones too. No model made them.

Licensing notes: [`docs/01-licensing-audit.md`](docs/01-licensing-audit.md).

Canadian AI Solutions Inc. is a private company and is not associated with the Government of Canada.
