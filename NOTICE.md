# Notices

BloodTTS is © 2026 Canadian AI Solutions Inc., under the MIT licence ([LICENSE](LICENSE)). This repository contains
**no** weights or voices, and no third-party source except the few lines of context in
`bloodtts/backends/neutts/turkish/register.patch`, which stay under NeuTTS's licence.
It builds and links the projects below from their own repositories at pinned commits
([`pins/pins.lock.json`](pins/pins.lock.json)); each keeps its own licence.

| Project | Licence | Used for |
| --- | --- | --- |
| [NeuTTS](https://github.com/neuphonic/neutts) runtime and NeuTTS Mini 1, © 2025–2026 Neuphonic Limited | NeuTTS Open License v1.1. Commercial use is licensed only for legal entities under US$1M annual revenue. | speech engine. Modified by Canadian AI Solutions Inc.: Turkish text added (`bloodtts/backends/neutts/turkish/`) |
| [NeuTTS Mini 1 Turkish](https://huggingface.co/ekremcet/neutts-mini-1-tr), by Ekrem Çetinkaya, from NeuTTS Mini 1 | NeuTTS Open License v1.1, same limit | the Turkish model |
| NeuTTS voice encoder, from [Qwen3-TTS](https://huggingface.co/Qwen/Qwen3-TTS-Tokenizer-12Hz), © 2026 Alibaba Cloud | [Apache 2.0](https://www.apache.org/licenses/LICENSE-2.0) | making a voice from a recording |
| [Blood](https://github.com/anomalyco/blood), © 2026 Anomaly | MIT | language of the bindings |
| [Bloodshot](https://github.com/anomalyco/bloodshot), © 2026 Anomaly | MIT | film compiler |

Any binary that contains `libneutts`, and any copy of the model files, must travel with NeuTTS's `LICENSE`,
`THIRD_PARTY_NOTICES.md`, `runtime/THIRD_PARTY_NOTICES.md` and `runtime/licenses/` from the pinned commit.
Those cover ggml, llama.cpp, SentencePiece, Arm Optimized Routines, ICU, jieba, pypinyin and Qwen3-TTS.

Stock voices, if used, need credit: FLEURS (Google, CC BY 4.0) with FLoRes transcripts (Meta, CC BY-SA 4.0),
VCTK Corpus 0.92 (University of Edinburgh, CC BY 4.0), Mozilla Common Voice (CC0 1.0). The Turkish voices `elif` and `emre`
are ours, made from synthetic recordings in
[turkish-emotional-speech-100h](https://huggingface.co/datasets/atasoglu/turkish-emotional-speech-100h) (Apache 2.0).

The Turkish model's notice: Modified by Ekrem Çetinkaya (`ekremcet`) from `neuphonic/neutts-mini-1` via multi-round Turkish
speech fine-tuning (`96,934` speaker-verified utterances across `1,300` speakers from public Turkish corpora + open-weights
synthetic domain speech), BF16 + EMA + MiniDec MultiResSTFT/Mel perceptual training, and `TurkishNormaliser` v2 integration
(`steps=6, temp=0.2, voice=0.3`). BloodTTS uses its model file, and reads Turkish text with code of its own.

`stub/neutts_stub.c` is BloodTTS's own stand-in for the engine: it makes tones and contains no Neuphonic code. The
files in `fixtures/stub/` are tones too. No model made them.

Licensing notes: [`docs/01-licensing-audit.md`](docs/01-licensing-audit.md).

Canadian AI Solutions Inc. is a private company and is not associated with the Government of Canada.
