# 01 · Licensing notes

What BloodTTS links, runs and passes on, and what each licence asks for. Read on 2026-12-30 against the pins in
[`pins/pins.lock.json`](../pins/pins.lock.json). This is an engineering summary, not legal advice: read the licences
yourself before you rely on them.

- **BloodTTS's own code is MIT.** Use it as you like.
- **NeuTTS Mini 1 is not.** Commercial use, including of the audio it makes, is licensed only to companies under US$1M in
  annual revenue ([section 2](#2-what-the-neutts-open-license-v11-requires)).
- **No weights, voices or tokens are in this repository.** `scripts/check-no-gated-assets.sh` enforces it.

## 1. Inventory

### Code

| Component | Where it enters BloodTTS | Licence | Obligations |
| --- | --- | --- | --- |
| NeuTTS runtime (`runtime/`), © 2025–2026 Neuphonic Limited | linked as `libneutts`, with Turkish text added | **NeuTTS Open License v1.1** (22 Dec 2026) | Sections 4, 5, 7, 11 below |
| ggml `d9fe7bff` (incl. llamafile matmul, YaRN code) | compiled into `libneutts` | MIT | keep copyright and licence text |
| llama.cpp Unicode tables and BPE tokenizer | compiled in | MIT | same |
| SentencePiece-derived unigram tokenizer (© 2016 Google) | compiled in | Apache 2.0 | licence text, notice of changes (upstream's) |
| Arm Optimized Routines (`vmath.h`) | compiled in | MIT | keep notice |
| ICU 78.3, trimmed | downloaded at build, compiled in | Unicode License v3 | keep notice |
| jieba, pypinyin, pypinyin-dict (Chinese front-end and data) | compiled in, even though BloodTTS doesn't speak Chinese | MIT | keep notices |
| Open JTalk, MeCab, NAIST dictionary | **not built** (`-DNEUTTS_JAPANESE=OFF`) | BSD 3-Clause | none while off |
| KleidiAI | Android only | Apache 2.0 | none (not our target) |
| eSpeak NG | only in `neutts[torch]` for the older models; **Mini 1 does not use it** | GPL 3.0+ | none, provided nobody installs `neutts[torch]` into a shipped product |
| Blood `v0.0.28` (`c3b7430d`) | compiler and standard library for the bindings | MIT, © 2026 Anomaly | keep notice in anything that includes its code |
| Bloodshot `v0.1.1` (`ff7732d4`), built with Blood `0.0.23` | film compiler | MIT, © 2026 Anomaly | keep notice |
| Bloodshot's bundled fonts | in films, if used | SIL OFL 1.1 | font licence travels with the font |
| FFmpeg 8.1.3 shared libraries | in Bloodshot's Linux release archive, dynamically linked | LGPL 3.0 | applies to redistributing Bloodshot, not to the films it encodes |

Upstream's full lists: `THIRD_PARTY_NOTICES.md` and `runtime/THIRD_PARTY_NOTICES.md` with `runtime/licenses/`
at the pinned commit. Neither tree has a file named `NOTICE`, so section 4(d) of the licence currently has
nothing to carry, but 4(c) still requires keeping every notice.

### Models (gated)

| File | Size | Licence | Note |
| --- | --- | --- | --- |
| `neutts-backbone-q8_0.gguf` | 54.1 MB | NeuTTS Open License v1.1 | holds Qwen3-TTS's text tokenizer (Apache 2.0, © 2026 Alibaba Cloud) |
| `neutts-decoder-q8_0.gguf` | 24.5 MB | NeuTTS Open License v1.1 | holds two Qwen3-TTS quantiser projections (Apache 2.0) |
| `neutts-voice-encoder-q8_0.gguf` | 49.2 MB | **Apache 2.0 as a whole file** | Qwen3-TTS-Tokenizer-12Hz's encoder, converted; cloning only |
| `turkish/neutts-backbone-q8_0.gguf`, from [ekremcet/neutts-mini-1-tr](https://huggingface.co/ekremcet/neutts-mini-1-tr) (not gated) | 54.1 MB | NeuTTS Open License v1.1 | Ekrem Çetinkaya's fine-tune of Neuphonic's backbone. A Derivative Work, so the same revenue limit applies, and its modification notice travels with it ([NOTICE.md](../NOTICE.md)). |
| `*.mlmodelc` | 122 MB | NeuTTS Open License v1.1 | Apple Neural Engine only; out of scope |

Repo `neuphonic/neutts-mini-1`, revision `0d00c58515ae2063ef41a9781a64005a0bab6ed0`. Checksums are in
[`pins/pins.lock.json`](../pins/pins.lock.json).

### Voices

Stock voices are `.mtv` files in upstream's git tree (not gated). Each is the model's encoding of 2 to 4 seconds
of one recording, and **each needs its transcript at run time**.

| Voice | Language | Recording | Recording licence | Transcript licence |
| --- | --- | --- | --- | --- |
| `arthur` (default `en`) | English, Southern England speaker | VCTK 0.92, `p232_010_mic1` | CC BY 4.0 | the corpus's own (CC BY 4.0) |
| `nora` | English | FLEURS `en_us` | CC BY 4.0 (Google) | **CC BY-SA 4.0** (FLoRes, Meta) |
| `camille` (default `fr`), `louis`, `elise` | French | FLEURS `fr_fr` | CC BY 4.0 (Google) | **CC BY-SA 4.0** (FLoRes, Meta) |
| `javier` (default `es`), `valeria` | Spanish | FLEURS `es_419` | CC BY 4.0 (Google) | **CC BY-SA 4.0** (FLoRes, Meta) |
| `elif` (default `tr`), `emre` | Turkish | synthetic, [turkish-emotional-speech-100h](https://huggingface.co/datasets/atasoglu/turkish-emotional-speech-100h); made by us, not in upstream's tree | Apache 2.0 | same |
| `amelia`, `oscar` | English | Mozilla Common Voice | CC0 1.0 | CC0; both are marked as replaced and "will be removed in a later version" |

Some recordings were cleaned with NVIDIA NemotronLabs RE-USE (OpenMDW 1.1) before encoding.

What follows from that:

- Every French stock voice comes from FLEURS. Using one means shipping (or at least passing at run time) a
  **CC BY-SA 4.0** sentence and crediting Google (FLEURS) and Meta (FLoRes).
- There is no Canadian French or Canadian English stock voice.
- To avoid that chain of credits, clone a voice you have the speaker's written permission to use. That needs the
  Apache 2.0 voice-encoder file.

## 2. What the NeuTTS Open License v1.1 requires

The text is Apache 2.0's structure with a commercial limit added. Section numbers are the licence's.

| § | Rule | Effect on BloodTTS |
| --- | --- | --- |
| 1 | "Legal Entity" includes every entity that controls, is controlled by, or is under common control with the acting one (control = direction of management, **50% or more** of shares, or beneficial ownership). "Threshold" = annual revenue of **US$1,000,000 or more**. "Output" = any audio or other content the Work generates. | The test is company-wide: it counts parents and the companies you control. |
| 1 | Derivative Works exclude works that "remain separable from, or merely link (or bind by name) to the interfaces of, the Work". | Blood bindings that only call `neutts.h` are BloodTTS's own code. A binary that *contains* `libneutts` still distributes the Work in Object form. |
| 2, 3 | Copyright and patent licences, both "subject to … the Commercial Use limitation". | Free to reproduce, modify, sublicense and distribute while under the threshold. |
| 4(a) | Give recipients a copy of the licence. | Ship `LICENSE` from the pinned commit with any binary that contains `libneutts` or with any copy of the weights. |
| 4(b) | **Modified files must carry prominent notices that you changed them.** | BloodTTS adds Turkish text to a copy of the runtime (`scripts/engine-source.sh`). The three files `register.patch` changes each say so; the reader itself is a new file of ours. The checkout stays clean, and `scripts/repro-upstream.sh` still builds it as it is. A binary with the change is a Derivative Work under the same licence and the same threshold. |
| 4(c) | Keep all copyright, patent, trademark and attribution notices. | Carry `THIRD_PARTY_NOTICES.md`, `runtime/THIRD_PARTY_NOTICES.md` and `runtime/licenses/` with any distribution. [`NOTICE.md`](../NOTICE.md) in this repo is BloodTTS's own summary, not a replacement. |
| 5(a) | Rights for **Commercial Use of the Work, Derivative Works, or Outputs** are conditional on You or Your Legal Entity **not exceeding the Threshold**. | Narration in a marketing film, a paid product or a client deliverable is Commercial Use of Outputs. It is licensed only while the Legal Entity's annual revenue is under US$1M. |
| 5(b) | Commercial Use by a Legal Entity over the Threshold "is not licensed under this Agreement". | Over the line, you need a paid licence from Neuphonic before any further commercial use. |
| 7 | No right to use Neuphonic's names or marks beyond describing origin. | "Narration by NeuTTS Mini 1 (Neuphonic)" as attribution is fine. No Neuphonic logo, and no product name that contains "NeuTTS". |
| 11 | **Automatic and immediate termination** on any breach; then cease all use and delete all copies. No cure period. | One slip (a shipped weight without the licence, commercial use over the threshold) ends the licence. |

## 3. Getting the model

- The weights download from Hugging Face for an account that has accepted the terms on the model page and agreed to
  share its Hugging Face information with Neuphonic. Access is per person, not per company.
- Upstream's `runtime/scripts/get_models.sh` reads `HF_TOKEN` or the saved login, checks every file against the
  repo's `SHA256SUMS`, and says the token "is for this computer only: an app must never contain it".
- The program ships **no weights and no downloader**: you bring files you downloaded yourself. No script here reads,
  stores or prints a token, and the scripts refuse a models folder inside the repository.
- The demo page at `blood-tts.canadian-ai.ca` serves the backbone, the decoder, the voice encoder and the Turkish backbone, as published, under section 4, with
  `LICENSE` and the third-party notices beside them and a link to the licence before loading
  ([how](09-browser.md#the-model)). If you host a copy yourself, ask Neuphonic first.

## 4. Telemetry and privacy

- Upstream's Python package and phone libraries send anonymous usage counts by default (calls, languages, speed,
  errors, library version, platform, processor type, and an app's bundle ID). Never text or audio.
- In the C library itself, upstream's `telemetry.h` says "Nothing here writes a file or sends anything": the
  platform layers and the Python package do the sending. The desktop `neutts` tool therefore only counts.
- BloodTTS builds with `-DNEUTTS_TELEMETRY_DEFAULT=-1` (reporting compiled out), sets `options.telemetry = 0`, and
  runs with `NEUTTS_TELEMETRY=0 DO_NOT_TRACK=1`. The build record shows whether the telemetry endpoint string is
  in the binary.
- If you use the Python package, pass `telemetry=False` or set `NEUTTS_TELEMETRY=0` before the first
  model opens.

## 5. Responsible use

The demo page asks each person who clones a voice to confirm that it is their own or that they have permission, and it
makes the voice on their own device. The model page asks users to clone a voice only with the speaker's permission and not to use the model to
deceive or harm people. Say that narration is synthetic where your audience would want to know.

## 6. What the licences leave open

| Question | Who can answer |
| --- | --- |
| How is "annual revenue" measured: fiscal or trailing year, gross or net, which exchange rate? | Neuphonic |
| May audio made while under the threshold stay in commercial use after a company crosses it? | Neuphonic |
| If you sell narration to customers, does the threshold apply to you, to them, or to both? | Neuphonic |
| Does the CC BY-SA 4.0 transcript of a FLEURS voice attach any ShareAlike duty to a product that bundles it, or to audio spoken in that voice? | a lawyer |

The licence changed from Apache 2.0 to the Open License on 14 January 2026 and was revised to v1.1 on 22 December
2026. Re-read `LICENSE` at every pin bump. `evidence/01/upstream-hashes.txt` has the hash of the text read here.
