# 09 · In the browser, and beside Pipecat

BloodTTS runs in two more places besides the command line: a web page, and a [Pipecat](https://github.com/pipecat-ai/pipecat) voice agent. Both use the same Blood code for splitting, stitching, word times and captions.

## The page

`dist/web/`, for `blood-tts.canadian-ai.ca`. You type a line; your own computer reads it out loud and each word lights up as it is spoken. English, French, Spanish and Turkish, and [a voice you record](#the-globe-languages-and-your-own-voice). Then you can keep the audio, the subtitles and the word times. Nothing you type leaves the page: after the files load, it makes no requests.

```sh
scripts/build-wasm.sh                              # the engine, once: about ten minutes
scripts/build-web.sh                               # the page
node scripts/serve-web.mjs --models ~/neutts-models # http://localhost:4488, with your own copy of the model
```

| File | What | Size |
| --- | --- | --- |
| `bloodtts.wasm` | our Blood code, from the same sources as the program ([`web/blood/web.blood`](../web/blood/web.blood) is the way in) | 0.11 MB |
| `engine.wasm`, `engine.js` | Neuphonic's engine and our C adapter, compiled with Emscripten | 6.0 MB |
| `worker.js` | runs both off the main thread and copies between their two memories | 9 KB |
| `app.js`, `words.js`, `morph.js` | the page, its words in four languages, and the card that grows into a screen | 60 KB |
| voices | Arthur (VCTK), Camille, Javier and Valeria (FLEURS), CC BY 4.0; Elif and Emre (synthetic) | 0.5 MB |
| the model | Neuphonic's backbone and decoder, in parts, never in this repository | 78.5 MB |
| Turkish | its own backbone, downloaded only by those who pick it | 54.1 MB |
| the voice encoder | downloaded only by those who clone a voice | 49.2 MB |

It needs WebAssembly SIMD and threads, so the server must send the two isolation headers in [`_headers`](../web/page/_headers). Relaxed SIMD stays off, because not every current browser has it.

### The globe: languages and your own voice

The globe grows into a screen of cards, one for each language and one for **Clone a voice**, which grows to fill the whole page.
The motion is our [card to screen](https://brand.canadian-ai.ca/r/cai-ref-card-to-screen.json) reference, written without
React in [`morph.js`](../web/page/morph.js): it can be dragged down or turned round halfway, Escape goes back a step, and with
reduced motion it just appears. Each card says which voices it has and how much is left to download.

- **English, French and Spanish** are one model, so changing between them downloads nothing.
- **Turkish** is [another model](https://huggingface.co/ekremcet/neutts-mini-1-tr), Ekrem Çetinkaya's version of Neuphonic's. Its
  decoder is the same file, so only the backbone downloads. One model is open at a time, to keep memory down. Its text
  goes through [our own reader](../bloodtts/backends/neutts/turkish/): numbers with their endings ("9'da" is "dokuzda"),
  money, dates, ordinals, short forms. `tests/turkish_test.cpp` has 41 lines it must read exactly.
- **Clone a voice** records in the page, or takes a file, and makes the voice in the visitor's browser. The recording is
  never sent or saved. It asks for the exact words and for a tick that the voice may be used. The voice is kept in this browser if
  the visitor wants, with **Delete this voice** beside it. It speaks the languages of the model it was made with: English,
  French and Spanish, or Turkish.

Tested in Chrome 146 at phone width with the real model: each language and voice, a voice recorded through a pretend
microphone that played a spoken clip, and all of it again with the internet off. A speech recogniser wrote down what was said,
and it matched. Not tested: a real microphone, a real phone, other browsers, or how natural it sounds to native listeners.

### Speed

Same laptop, 4 threads, the same three short sentences as [the Kokoro comparison](#beside-kokoro). Real-time factor is the time taken
for a second of speech, so lower is faster:

| | English | French |
| --- | --- | --- |
| BloodTTS, native | 0.169 | 0.140 |
| **BloodTTS, in Chrome 146** | **0.311** | **0.293** |
| Kokoro, native, ONNX Runtime | 0.651 | 0.526 |

So the page runs at about half the speed of the program, and still about twice as fast as Kokoro does outside a browser. The page opens
the model in 1.9 s once it has the files, and holds about 380 MB. With fewer threads (in Node 20): 0.50 on two, 0.76 on one, so an
older laptop should still keep up. [Raw numbers](../benchmarks/results/real/browser/). The adapter's 115 checks also pass in WebAssembly.

The first build took more than twice as long as the speech it made (2.1 on four threads). About 90% of the time was in `fmaf`: WebAssembly SIMD has no fused multiply-add, so upstream's portable kernel called a slow software version for every number. Upstream also has an AVX2 kernel, and Emscripten can compile that to WebAssembly SIMD. `build-wasm.sh` does so, with the source unchanged, and defines a fused multiply-add as a multiply and an add. The kernel checks itself bit for bit against the portable path when it starts, and both now round the same way.

The rounding does differ from the native engine's, so the browser's audio is not byte for byte the program's.

### What was checked

In Chrome 146, by driving the page: loading the model by download and by choosing the two files, speaking in both languages,
words lighting up in place (quotation marks, a dash, "Dr." and "$12.50" included), stopping (0.2 s), empty and wordless
text, speaking again after an error, a 500-pixel-wide window, and that no request leaves the page's own address. The console
stayed clean under the security headers in [`_headers`](../web/page/_headers). Not checked: Safari, Firefox, a real phone.

On the live address (30 December 2026, Chromium at phone width on the same laptop, with real clicks): the voice loaded in 8.4 s, spoke in English and French at a real-time factor of 0.40 and 0.30, the words lit up, the audio saved, a second visit was ready in 1.0 s without downloading the model again, and nothing went to another site. On a local copy, a part with one wrong byte was refused and not kept.

### Live

**<https://blood-tts.canadian-ai.ca>**, on Cloudflare since 30 December 2026. It serves files and runs no code of ours on a server. To publish a change:

```sh
scripts/build-web.sh --models ~/neutts-models && cd web && wrangler deploy    # settings are in web/wrangler.jsonc
```

- **Cost.** Cloudflare serves static files free, without a limit, and doesn't charge for bandwidth ([its pricing](https://developers.cloudflare.com/workers/static-assets/billing-and-limitations/)). Speech runs on the visitor's processor, so more visitors cost nothing more. Adding a server script that runs on every request, or turning on Workers Caching, would end that.
- **Privacy.** The page has no analytics script, no cookies and no usage events. We don't collect what people type or make. Cloudflare counts requests to the address, as it does for any site it serves.

### The model

The page serves Neuphonic's two files itself, under section 4 of their licence, which allows passing on copies with the licence. Neuphonic's Hugging Face page also asks each person who downloads there to accept the terms. If you host a copy yourself, read the [licensing notes](01-licensing-audit.md) and ask Neuphonic first.

- The Turkish backbone and the voice encoder come from Ekrem Çetinkaya's public repository, and go on the page only if they are in the models folder and match [`pins.lock.json`](../pins/pins.lock.json).
- `build-web.sh --models <folder>` checks the weights against Neuphonic's `SHA256SUMS`, then splits them into parts of 24 MiB, because a free static file on Cloudflare may be 25 MiB at most. The browser joins the parts and refuses a file whose hash is wrong.
- The licence and notices sit beside the files, and the page links the licence under the Load button: "Loading it means you accept Neuphonic's licence."
- **Save locally** (a tick box under the Load button, ticked to begin with) keeps the files in the visitor's browser, so the next visit downloads nothing and the Load button says so. It uses the browser's cache storage, because `localStorage` holds about 5 MB, and it asks the browser not to clear them when space runs low, which the browser may refuse. **Remove it** deletes them. Unticked, nothing is kept. If a browser can't save them, the page says so.
- **To take the model down:** run `scripts/build-web.sh` without `--models` and deploy. The page then asks visitors for their own copy, as it did at first.

### The offline app

**Get the offline app** installs this same page, in a window of its own with its own icon. There is no second program to build, sign or update.

- **With no internet:** saving the voice, or installing, also keeps a copy of the page (6.6 MB) through [`sw.js`](../web/page/sw.js). After that it opens, loads and speaks with no connection. An installed app loads its saved voice as it opens.
- **Where the button works by itself:** Chrome and Edge, which let a page open their install dialog. Accepting it also downloads the voice. Elsewhere the button shows the steps: Share, then Add to Home Screen on an iPhone or iPad; File, then Add to Dock in Safari on a Mac. Those two keep an app's storage apart from the browser's, so the voice has to be loaded once inside the app.
- **Updates:** a new version downloads in the background and takes over the next time the app is opened. `build-web.sh` writes the hash of every file into `sw.js`, so a copy is one whole version or it isn't used.
- **Without "Save locally":** nothing is kept, the page included. **Remove it** deletes both. Uninstalling the app is done from the browser or the system, like any other.
- **Taking the model down** stops new downloads. Copies already saved keep working until their owners remove them.

Tested in Chrome 146 on one computer, installing with its real dialog. Not tested: Edge, Safari, Firefox, Android, iPhone.

### Favicon and share card

- `favicon.svg` and `favicon.ico` are the Canadian AI mark, unchanged from the company sites; the SVG turns white in dark mode. `apple-touch-icon.png` is the same mark on light grey, because iPhones put see-through icons on black. The `icon-*.png` files are that for the installed app; the "maskable" one leaves room for Android to crop it to a circle.
- `og-image.png` (1200 x 630) and `og-video.mp4` (4 s, loops) come from the [OG Image Generator](https://og-image-video.vercel.app). To remake them: preset Split, theme Paper, eyebrow "BloodTTS", site "blood-tts.canadian-ai.ca", title "Type a line. Your own computer reads it out loud.", description "Free text to speech in English and French. It runs in your browser, and nothing you type is sent anywhere."
- Most apps show the still image in a link preview. Only some play `og:video`.
- After a rebuild, restart `wrangler dev`: it can list the folder while the build is still writing it, and then answers 404 for the files written last.

## Pipecat

[`integrations/pipecat/`](../integrations/pipecat/) is a `TTSService` for Pipecat 1.x. Pipecat runs the conversation: turns, transports, resampling, metrics. BloodTTS is the voice inside it.

It drives a new command, `bloodtts pipe`, which keeps one model open and takes a line of JSON per request:

```
in    {"text": "Hello there."}
out   {"pcm": 8192}   then 8192 bytes of 16-bit 24 kHz mono, as they are made
      {"done": true, "seconds": 0.9, "first_audio_ms": 41.0, "total_ms": 150.2, "words": [["Hello", 0.0, 0.4], ...]}
```

Anything sent while it is speaking stops it, an empty line included. That is what an interruption is, and the model stays open.

### Beside Kokoro

Pipecat's own local voices include Kokoro, which runs natively on ONNX Runtime. Same three sentences, same laptop, one request at a time ([`benchmarks/compare_kokoro.py`](../benchmarks/compare_kokoro.py), raw rows in [`benchmarks/results/real/kokoro/`](../benchmarks/results/real/kokoro/)):

| Language | Threads | Engine | First audio p50 / p95 | Real-time factor p50 / p95 | Opens in | Peak memory |
| --- | --- | --- | --- | --- | --- | --- |
| English | 4 | BloodTTS | 63 / 99 ms | 0.169 / 0.277 | 0.54 s | 221 MB |
| English | 4 | Kokoro, ONNX Runtime | 1650 / 2481 ms | 0.651 / 0.681 | 4.85 s | 638 MB |
| English | 4 | Kokoro int8, ONNX Runtime | 1784 / 2811 ms | 0.703 / 0.752 | 1.89 s | 382 MB |
| French | 4 | BloodTTS | 73 / 95 ms | 0.14 / 0.154 | 0.29 s | 219 MB |
| French | 4 | Kokoro, ONNX Runtime | 1779 / 2382 ms | 0.526 / 0.559 | 2.33 s | 639 MB |
| French | 4 | Kokoro int8, ONNX Runtime | 1857 / 2535 ms | 0.56 / 0.577 | 1.24 s | 398 MB |

How to read it:

- These are different models. This compares what they cost to run, not how they sound; nobody has compared that yet.
- BloodTTS sends sound while it speaks. `kokoro-onnx` hands over a sentence when all of it is made, so its first sound waits for the whole sentence. That is how Pipecat's own service uses it.
- Kokoro is Apache 2.0, with no limit on commercial use. NeuTTS Mini 1 has one, at US$1M of yearly revenue. For some teams that settles it.

## Not done

- WebGPU, and relaxed SIMD for browsers that have it. Neither has been measured, so neither is promised.
- An ARM build. Upstream has kernels for it; nobody has run BloodTTS on one.
- Kokoro in the browser, for a like-for-like row.
- Phones: the page is laid out for them, and has not been tried on one.
- PyPI. `pipecat-bloodtts` installs from this repository.
