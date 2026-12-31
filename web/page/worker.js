// BloodTTS off the main thread. Two WebAssembly modules, each with its own memory: `bloodtts.wasm` is our Blood code,
// `engine.wasm` is Neuphonic's engine behind the same C adapter the program links. The functions below answer our code's
// btts_* calls by copying the arguments into the engine's memory and the answers back.
// Turkish is a model of its own: another backbone, and the same decoder. One model is open at a time, to keep memory down.
const DECODER = 'neutts-decoder-q8_0.gguf', ENCODER = 'neutts-voice-encoder-q8_0.gguf', BACKBONE = {main: 'neutts-backbone-q8_0.gguf', tr: 'turkish/neutts-backbone-q8_0.gguf'};
const enc = new TextEncoder(), dec = new TextDecoder();
let E, B, stop, list, model = 0n, open = '', threads = 4, voices = {}, sent = {};
const held = {}; // model files this visit has, by name, so going back to a language downloads nothing
const ours = (p, n) => new Uint8Array(B.memory.buffer, p >>> 0, n >>> 0);
const theirs = (p, n) => new Uint8Array(E.wasmMemory.buffer, p >>> 0, n >>> 0);

const lend = (pairs, call) => { // copies our bytes in, calls the engine, frees them
  const held = pairs.map(([p, n]) => { const q = E._malloc((n >>> 0) || 1); theirs(q, n).set(ours(p, n)); return q; });
  try { return call(...held); } finally { held.forEach((q) => E._free(q)); }
};
const fill = (p, bytes, call) => { // the engine writes up to `bytes`, then they are copied to us
  const q = E._malloc(bytes || 1);
  try { const n = call(q); ours(p, bytes).set(theirs(q, bytes).slice()); return n; } finally { E._free(q); }
};
const env = {
  btts_version: (p, n) => BigInt(fill(p, n, (q) => E._btts_version(q, n))),
  btts_engine_is_stub: () => E._btts_engine_is_stub(),
  btts_error: (p, n) => BigInt(fill(p, n, (q) => E._btts_error(q, n))),
  btts_open: (a, an, b, bn, c, cn, t) => lend([[a, an], [b, bn], [c, cn]], (x, y, z) => E._btts_open(x, an, y, bn, z, cn, t)),
  btts_voice_open: (m, a, an, b, bn, c, cn) => lend([[a, an], [b, bn], [c, cn]], (x, y, z) => E._btts_voice_open(m, x, an, y, bn, z, cn)),
  btts_voice_create: (m, e, en, s, sn, rate, t, tn, l, ln, o, on) => {
    const q = E._malloc(sn * 4); theirs(q, sn * 4).set(ours(s, sn * 4));
    try { return lend([[e, en], [t, tn], [l, ln], [o, on]], (a, b, c, d) => E._btts_voice_create(m, a, en, q, sn, rate, b, tn, c, ln, d, on)); } finally { E._free(q); }
  },
  btts_start: (m, v, a, an, b, bn, seed, s) => lend([[a, an], [b, bn]], (x, y) => E._btts_start(m, v, x, an, y, bn, seed, s)),
  btts_read: (j, p, n) => { if (Atomics.load(stop, 0)) E._btts_cancel(j); return fill(p, n * 4, (q) => E._btts_read(j, q, n)); },
  btts_wait: (j) => E._btts_wait(j),
  btts_job_error: (j, p, n) => BigInt(fill(p, n, (q) => E._btts_job_error(j, q, n))),
  btts_samples: (j) => E._btts_samples(j),
  btts_cut_short: (j) => E._btts_cut_short(j),
  btts_first_audio_ms: (j) => E._btts_first_audio_ms(j),
  btts_total_ms: (j) => E._btts_total_ms(j),
  btts_word_count: (j) => E._btts_word_count(j),
  btts_word: (j, i, p, n, a, b, c, d) => { // text, then start, end, source begin and end, 8 bytes each
    const q = E._malloc(n + 40), at = (q + n + 7) & ~7;
    try {
      const len = E._btts_word(j, i, q, n, at, at + 8, at + 16, at + 24);
      ours(p, n).set(theirs(q, n).slice()); [a, b, c, d].forEach((to, k) => ours(to, 8).set(theirs(at + 8 * k, 8).slice()));
      return len;
    } finally { E._free(q); }
  },
  btts_free: (j) => E._btts_free(j),
  page_give: (what, p, n) => {
    const bytes = ours(p, n).slice(), name = {1: 'words', 2: 'srt', 3: 'wav', 4: 'pcm', 9: 'problem'}[what];
    if (name === 'pcm') postMessage({type: 'pcm', pcm: bytes}, [bytes.buffer]);
    else sent[name] = name === 'wav' ? bytes : dec.decode(bytes);
  },
};
/** Calls one of our exports with strings and samples as (pointer, length). */
const call = (name, ...args) => {
  const lent = [], flat = args.flatMap((a) => {
    if (typeof a !== 'string' && !(a instanceof Float32Array)) return [a];
    const b = typeof a === 'string' ? enc.encode(a) : new Uint8Array(a.buffer, a.byteOffset, a.byteLength), p = B.blood_alloc(b.length || 1, 16) >>> 0; if (!p) throw new Error('out of memory');
    ours(p, b.length).set(b); lent.push([p, b.length || 1]); return [p, a.length === undefined || typeof a === 'string' ? b.length : a.length];
  });
  sent = {};
  const r = B[name](...flat);
  lent.forEach(([p, n]) => B.blood_free(p, n));
  if (sent.problem) throw new Error(sent.problem);
  return r;
};

/** The model file from this browser's cache, or downloaded with progress, and kept for next time if the visitor
 *  ticked "Save locally" (`save`). `file` says how many parts
 *  the server split it into and what the whole must hash to; a server that has it in one piece gives no `file`. */
const fetchModel = async (url, name, onBytes, file, save) => {
  const has = await caches.has('bloodtts-model-1').catch(() => null), cache = has || (save && has === false) ? await caches.open('bloodtts-model-1').catch(() => null) : null, hit = await cache?.match(url);
  if (hit && !(file && +hit.headers.get('content-length') !== file.bytes)) { const b = new Uint8Array(await hit.arrayBuffer()); onBytes(b.length); return b; }
  const parts = [];
  for (const from of file ? Array.from({length: file.parts}, (_, i) => `${url}.part${i}`) : [url]) {
    const res = await fetch(from, has === null ? {} : {cache: 'no-store'}); if (!res.ok) throw new Error(`couldn't download ${name} (${res.status})`); // the only copy that stays is ours
    for (const r = res.body.getReader(); ;) { const {done, value} = await r.read(); if (done) break; parts.push(value); onBytes(value.length); }
  }
  const blob = new Blob(parts), bytes = new Uint8Array(await blob.arrayBuffer());
  if (file && [...new Uint8Array(await crypto.subtle.digest('SHA-256', bytes))].map((b) => b.toString(16).padStart(2, '0')).join('') !== file.sha256) throw new Error(`${name} arrived damaged`);
  if (save) await cache?.put(url, new Response(blob, {headers: {'content-length': blob.size}})).catch(() => {});
  return bytes;
};
const write = (path, bytes) => { E.FS.mkdirTree(path.slice(0, path.lastIndexOf('/'))); E.FS.writeFile(path, bytes); };


const start = async (flag) => {
  stop = new Int32Array(flag); threads = Math.max(1, Math.min(4, (navigator.hardwareConcurrency || 4) - 1));
  const {default: createEngine} = await import('./engine.js');
  const [engine, own, l] = await Promise.all([createEngine(), fetch('bloodtts.wasm').then((r) => r.arrayBuffer()), fetch('assets.json').then((r) => r.json())]);
  E = engine; list = l; B = (await WebAssembly.instantiate(own, {env})).instance.exports; B.__wasm_call_ctors?.();
  await Promise.all(list.data.map(async (f) => write(`/data/${f}`, new Uint8Array(await (await fetch(`data/${f}`)).arrayBuffer()))));
  voices = {...list.voices, ...voices};
};
/** Gets the files `names`, from this visit, the visitor's own (`files`), this browser's cache or the server. */
const gather = async (names, {files, modelUrl, save}) => {
  let got = 0; const tick = (n) => { got += n; postMessage({type: 'progress', got}); };
  for (const name of names) if (!held[name]) held[name] = files?.[name] ?? new Blob([await fetchModel(modelUrl + name, name, tick, list.files?.[name], save)]);
};
const bytesOf = async (name) => new Uint8Array(await held[name].arrayBuffer());
/** Opens the model of `set`, closing the one before it. */
const use = async (set) => {
  if (open === set) return;
  postMessage({type: 'opening'});
  for (const v of Object.values(voices)) if (v.handle) { E._btts_voice_close(v.handle); v.handle = 0n; }
  if (model) E._btts_close(model); model = 0n; open = '';
  for (const name of [BACKBONE[set], DECODER]) write(`/model/${name}`, await bytesOf(name));
  try { model = call('bloodtts_open', `/model/${BACKBONE[set]}`, `/model/${DECODER}`, '/data', threads); }
  finally { for (const name of [BACKBONE[set], DECODER]) E.FS.unlink(`/model/${name}`); } // it is in the engine's memory now
  open = set;
};
const load = async (d) => {
  const t0 = performance.now(); if (!E) await start(d.flag);
  await gather([BACKBONE[d.set], DECODER], d); await use(d.set);
  postMessage({type: 'ready', set: d.set, threads, ms: performance.now() - t0});
};
const speak = async ({text, voice, language, live}) => {
  const v = voices[voice], path = `/voices/${voice}.mtv`;
  if (!v.handle) { write(path, v.mtv ?? new Uint8Array(await (await fetch(`voices/${voice}.mtv`)).arrayBuffer())); v.handle = call('bloodtts_voice', model, path, v.transcript, v.language); }
  Atomics.store(stop, 0, 0);
  call('bloodtts_speak', model, v.handle, voice, text, language, 1n, live ? 1 : 0);
  postMessage({type: 'spoken', words: JSON.parse(sent.words), srt: sent.srt, wav: sent.wav, stopped: Atomics.load(stop, 0) === 1}, [sent.wav.buffer]);
};
// Makes a voice from a recording, here: the recording is not sent anywhere. `remarks` is what the engine noticed (BTTS_VOICE_*).
const clone = async (d) => {
  if (!E) await start(d.flag);
  await gather([BACKBONE[d.set], DECODER, ENCODER], d); await use(d.set); postMessage({type: 'cloning'});
  const path = `/voices/${d.id}.mtv`; E.FS.mkdirTree('/voices'); write('/model/encoder.gguf', await bytesOf(ENCODER));
  let remarks; try { remarks = call('bloodtts_clone', model, '/model/encoder.gguf', d.samples, d.rate, d.transcript, d.language, path); } finally { E.FS.unlink('/model/encoder.gguf'); }
  const mtv = E.FS.readFile(path).slice(); voices[d.id] = {language: d.language, transcript: d.transcript, mtv};
  postMessage({type: 'cloned', id: d.id, set: d.set, threads, mtv, remarks});
};
const own = async ({id, voice}) => { if (voices[id]?.handle) E._btts_voice_close(voices[id].handle); if (voice) voices[id] = voice; else delete voices[id]; }; // a voice made on an earlier visit, or one to forget
const jobs = {load, speak, clone, own};
let queue = Promise.resolve();
onmessage = ({data}) => { queue = queue.then(() => jobs[data.type](data)).catch((e) => postMessage({type: 'problem', from: data.type, what: e.message, fatal: e instanceof WebAssembly.RuntimeError || data.type === 'load' || !model})); };
