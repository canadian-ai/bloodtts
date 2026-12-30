# 01 · Licensing and redistribution audit

Task: BloodTTS 01 (`m17bygne0bymwwfckp6hgp3sxd8n3sv9`). Audited on 2026-12-30 against the pins in
[`pins/pins.lock.json`](../pins/pins.lock.json).

This is an engineering inventory of what the licence texts say, with the open questions flagged. It is not
legal advice, and I am not a lawyer. Items marked **UNRESOLVED** need Neuphonic's written answer or counsel
before any public or paid release.

## Verdict for the sprint

- **Internal feasibility work is covered.** Building upstream's code, running it with weights that a CAI person
  downloaded under their own accepted terms, and making internal demo films are all within the NeuTTS Open
  License v1.1 as long as Canadian AI's Legal Entity is under the revenue threshold.
- **Nothing gated may enter this repository**, and the demo page is the only place CAI passes the weights on (section 3): no `.gguf`, no `.mlmodelc`, no token.
  `scripts/check-no-gated-assets.sh` enforces it.
- **A public release is not cleared.** Seven questions are open (the last section). The brief already forbids a
  public release, so none blocks tasks 02 to 04.

## 1. Inventory

### Code

| Component | Where it enters BloodTTS | Licence | Obligations |
| --- | --- | --- | --- |
| NeuTTS runtime (`runtime/`), © 2025–2026 Neuphonic Limited | linked as `libneutts`; built unmodified | **NeuTTS Open License v1.1** (22 Dec 2026) | Sections 4, 5, 7, 11 below |
| ggml `d9fe7bff` (incl. llamafile matmul, YaRN code) | compiled into `libneutts` | MIT | keep copyright and licence text |
| llama.cpp Unicode tables and BPE tokenizer | compiled in | MIT | same |
| SentencePiece-derived unigram tokenizer (© 2016 Google) | compiled in | Apache 2.0 | licence text, notice of changes (upstream's) |
| Arm Optimized Routines (`vmath.h`) | compiled in | MIT | keep notice |
| ICU 78.3, trimmed | downloaded at build, compiled in | Unicode License v3 | keep notice |
| jieba, pypinyin, pypinyin-dict (Chinese front-end and data) | compiled in, even though BloodTTS speaks only English and French | MIT | keep notices |
| Open JTalk, MeCab, NAIST dictionary | **not built** (`-DNEUTTS_JAPANESE=OFF`) | BSD 3-Clause | none while off |
| KleidiAI | Android only | Apache 2.0 | none (not our target) |
| eSpeak NG | only in `neutts[torch]` for the older models; **Mini 1 does not use it** | GPL 3.0+ | none, provided nobody installs `neutts[torch]` into a shipped product |
| Blood `v0.0.28` (`c3b7430d`) | compiler and standard library for the bindings | MIT, © 2026 Anomaly | keep notice in anything that includes its code |
| Bloodshot `v0.1.1` (`ff7732d4`), built with Blood `0.0.23` | film compiler (task 03) | MIT, © 2026 Anomaly | keep notice |
| Bloodshot's bundled fonts | in films, if used | SIL OFL 1.1 | font licence travels with the font; CAI films should use CAI's own licensed type |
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
| `*.mlmodelc` | 122 MB | NeuTTS Open License v1.1 | Apple Neural Engine only; out of scope |

Repo `neuphonic/neutts-mini-1`, revision `0d00c58515ae2063ef41a9781a64005a0bab6ed0`. Checksums are **not pinned**:
no weights were available to this run (see [01-setup-and-timings.md](01-setup-and-timings.md)).

### Voices

Stock voices are `.mtv` files in upstream's git tree (not gated). Each is the model's encoding of 2 to 4 seconds
of one recording, and **each needs its transcript at run time**.

| Voice | Language | Recording | Recording licence | Transcript licence |
| --- | --- | --- | --- | --- |
| `arthur` (default `en`) | English, Southern England speaker | VCTK 0.92, `p232_010_mic1` | CC BY 4.0 | the corpus's own (CC BY 4.0) |
| `nora` | English | FLEURS `en_us` | CC BY 4.0 (Google) | **CC BY-SA 4.0** (FLoRes, Meta) |
| `camille` (default `fr`), `louis`, `elise` | French | FLEURS `fr_fr` | CC BY 4.0 (Google) | **CC BY-SA 4.0** (FLoRes, Meta) |
| `amelia`, `oscar` | English | Mozilla Common Voice | CC0 1.0 | CC0; both are marked as replaced and "will be removed in a later version" |

Some recordings were cleaned with NVIDIA NemotronLabs RE-USE (OpenMDW 1.1) before encoding.

What follows from that:

- Every French stock voice comes from FLEURS. Using one means shipping (or at least passing at run time) a
  **CC BY-SA 4.0** sentence and crediting Google (FLEURS) and Meta (FLoRes).
- There is no Canadian French or Canadian English stock voice.
- **Recommendation:** for anything beyond the sprint, clone CAI's own narrator in English and French from 5 to 8
  second recordings made for the purpose, with the speaker's written permission. That removes the CC BY and
  CC BY-SA attribution chain, gives a consistent brand voice in both languages, and satisfies the model page's
  rule to clone a voice only with the speaker's permission. It needs the Apache 2.0 voice-encoder file.

## 2. What the NeuTTS Open License v1.1 requires

The text is Apache 2.0's structure with a commercial limit added. Section numbers are the licence's.

| § | Rule | Effect on BloodTTS |
| --- | --- | --- |
| 1 | "Legal Entity" includes every entity that controls, is controlled by, or is under common control with the acting one (control = direction of management, **50% or more** of shares, or beneficial ownership). "Threshold" = annual revenue of **US$1,000,000 or more**. "Output" = any audio or other content the Work generates. | The test is company-wide and can include ventures CAI controls. See section 4 below. |
| 1 | Derivative Works exclude works that "remain separable from, or merely link (or bind by name) to the interfaces of, the Work". | Blood bindings that only call `neutts.h` are CAI's own code. A binary that *contains* `libneutts` still distributes the Work in Object form. |
| 2, 3 | Copyright and patent licences, both "subject to … the Commercial Use limitation". | Free to reproduce, modify, sublicense and distribute while under the threshold. |
| 4(a) | Give recipients a copy of the licence. | Ship `LICENSE` from the pinned commit with any binary that contains `libneutts` or with any copy of the weights. |
| 4(b) | **Modified files must carry prominent notices that you changed them.** | Task 01 to 04 modify nothing: upstream is built from a clean checkout (the script refuses a dirty tree). If task 05 changes or ports upstream files, each changed file needs a header such as `Modified by Canadian AI Solutions Inc., <date>: <what>`, and the result is a Derivative Work under the same licence and the same threshold. |
| 4(c) | Keep all copyright, patent, trademark and attribution notices. | Carry `THIRD_PARTY_NOTICES.md`, `runtime/THIRD_PARTY_NOTICES.md` and `runtime/licenses/` with any distribution. [`NOTICE.md`](../NOTICE.md) in this repo is BloodTTS's own summary, not a replacement. |
| 5(a) | Rights for **Commercial Use of the Work, Derivative Works, or Outputs** are conditional on You or Your Legal Entity **not exceeding the Threshold**. | Narration in a marketing film, a paid product or a client deliverable is Commercial Use of Outputs. It is licensed only while the Legal Entity's annual revenue is under US$1M. |
| 5(b) | Commercial Use by a Legal Entity over the Threshold "is not licensed under this Agreement". | Over the line, CAI needs a paid licence from Neuphonic before any further commercial use. |
| 7 | No right to use Neuphonic's names or marks beyond describing origin. | "Narration by NeuTTS Mini 1 (Neuphonic)" as attribution is fine. No Neuphonic logo, and no product name that contains "NeuTTS". |
| 11 | **Automatic and immediate termination** on any breach; then cease all use and delete all copies. No cure period. | One slip (a shipped weight without the licence, commercial use over the threshold) ends the licence. Keep the guard script and the review trigger in force. |

## 3. Gated acquisition

- The weights download only for a Hugging Face account that has accepted the terms on the model page and agreed to
  share its Hugging Face information with Neuphonic. Access is per person, not per company.
- Upstream's `runtime/scripts/get_models.sh` reads `HF_TOKEN` or the saved login, checks every file against the
  repo's `SHA256SUMS`, and says the token "is for this computer only: an app must never contain it".
- The same script says an app may be given "a copy of its files on your own server", so Neuphonic contemplates
  re-hosting for one's own app. Whether CAI may re-host weights **for third parties** (an npm package, a public
  installer, an MCP server that downloads them) is **UNRESOLVED**: it would bypass the gate that collects each
  user's acceptance. Until answered, the program ships **no weights and no download helper that carries
  credentials**; its users bring weights they obtained themselves.
- **Exception, decided by the founder on 30 December 2026:** the demo page at `blood-tts.canadian-ai.ca` serves the
  backbone and decoder, unmodified, with `LICENSE` and the third-party notices beside them and a link to the licence
  before loading. The basis is section 4, which allows redistribution. The founder is asking Neuphonic to confirm;
  no answer yet. [Taking it down](09-browser.md#the-model) is one build and one deploy.
- BloodTTS rules, enforced by scripts in this repo:
  1. Weights live outside the repository. `repro-upstream.sh` and `pin-model-checksums.sh` refuse a models folder
     inside it.
  2. Only hashes and sizes are committed.
  3. No script reads, stores or prints a token.

## 4. The company-wide US$1M review trigger

The licence does not say how "annual revenue" is measured (fiscal or trailing year, gross or net, which exchange
rate), and it counts the whole Legal Entity. For a venture studio that matters: any venture in which CAI holds
50% or more, or otherwise directs management, is inside the same Legal Entity, and so is any parent of CAI.

Proposed standing rule, for the founder to approve:

1. **Owner:** the founder (or finance lead) owns the check. It is run at each quarter close and before any
   release that includes NeuTTS output or code.
2. **Measure:** consolidated gross revenue, trailing twelve months, of Canadian AI Solutions Inc. plus every entity
   under common control, converted to US dollars at the period's average rate. This is the most conservative
   reading.
3. **Review at US$750,000.** At that level, open the paid-licence conversation with Neuphonic and decide whether
   to license, or to swap the backend (the bindings keep the engine behind one interface for this reason).
4. **Hard stop at US$1,000,000** without a signed licence: no new commercial use of the runtime, weights or newly
   generated audio.
5. **Record** each check (date, figure, entities counted, who checked) where the board can read it.

## 5. Telemetry and privacy

- Upstream's Python package and phone libraries send anonymous usage counts by default (calls, languages, speed,
  errors, library version, platform, processor type, and an app's bundle ID). Never text or audio.
- In the C library itself, upstream's `telemetry.h` says "Nothing here writes a file or sends anything": the
  platform layers and the Python package do the sending. The desktop `neutts` tool therefore only counts.
- BloodTTS builds with `-DNEUTTS_TELEMETRY_DEFAULT=-1` (reporting compiled out), sets `options.telemetry = 0`, and
  runs with `NEUTTS_TELEMETRY=0 DO_NOT_TRACK=1`. The build record shows whether the telemetry endpoint string is
  in the binary.
- If a later task uses the Python package, pass `telemetry=False` or set `NEUTTS_TELEMETRY=0` before the first
  model opens.

## 6. Responsible use

The model page asks users to clone a voice only with the speaker's permission and not to use the model to
deceive or harm people. BloodTTS should (a) keep a signed consent record for every cloned voice, and (b) label
narration as synthetic wherever CAI's own disclosure practice calls for it.

## 7. Flagged, unresolved terms

| # | Question | Why it matters | Who can answer |
| --- | --- | --- | --- |
| U1 | How is "annual revenue" measured, and does the Legal Entity include CAI's ventures and any parent? | Decides when the paid licence is needed. | Neuphonic, counsel |
| U2 | What happens to Outputs made while under the Threshold once the entity crosses it? May existing films stay published? | A launch film outlives the quarter it was made in. | Neuphonic |
| U3 | If CAI offers narration to customers (CAI Reels, a hosted API, an MCP tool), whose threshold applies: CAI's, the customer's, or both? | A customer over US$1M could put CAI's service outside the licence. | Neuphonic, counsel |
| U4 | May CAI redistribute or re-host the gated weights to third parties, or must every end user pass the Hugging Face gate? | Decides the shape of task 06 (npm, CLI, MCP). The demo page already does it, by the founder's decision (section 3). | Neuphonic: asked for by the founder, open |
| U5 | Does the CC BY-SA 4.0 transcript of a FLEURS voice attach any ShareAlike duty to a product that bundles it, or to audio spoken in that voice? | Affects the French stock voices. Avoided entirely by cloning CAI's own voice. | counsel |
| U6 | Does NVIDIA's OpenMDW 1.1 (used to clean some recordings) add terms to the `.mtv` files? | Provenance of `arthur`, `louis`, `elise`, `nora`. | counsel |
| U7 | "BloodTTS" uses the name of Anomaly's language. Blood's MIT licence grants no trademark right, and neither repository states a trademark policy. | Naming a public product. | Anomaly |

Smaller notes: the licence was changed from Apache 2.0 to the Open License on 14 January 2026 and revised to
v1.1 on 22 December 2026, eight days before this audit. Terms are moving; re-read `LICENSE` at every pin bump.
`evidence/01/upstream-hashes.txt` has the hash of the text audited here.
