import {SAY, T} from './words.js';
import {cardToScreen} from './morph.js';
// The page: a line of type you can edit, which lights up word by word as BloodTTS speaks it. All the work is in worker.js.
const $ = (id) => document.getElementById(id), go = $('go'), text = $('text'), read = $('read'), note = $('note'), wave = $('wave');
const HF = 'https://huggingface.co/neuphonic/neutts-mini-1', LINKS = {own: {href: HF, text: () => 'huggingface.co'}, terms: {href: 'neutts-licence.txt', text: () => ({en: 'Neuphonic’s licence', fr: 'la licence de Neuphonic', es: 'la licencia de Neuphonic', tr: 'Neuphonic’in lisansını'})[lang]}, built: {href: 'https://canadian-ai.ca/', text: () => 'Canadian AI Solutions'}};
let lang = Object.keys(T).find((l) => navigator.language?.toLowerCase().startsWith(l)) ?? 'en', state = 'cold', worker, voices = {}, flag, assets, audio, playing, bars = [], chosen;
const say = (s, bad = false) => { note.textContent = s; note.classList.toggle('bad', bad); };
// Which model files a language needs. Turkish has a backbone of its own; making a voice also needs the encoder.
const MAIN = 'neutts-backbone-q8_0.gguf', DECODER = 'neutts-decoder-q8_0.gguf', ENCODER = 'neutts-voice-encoder-q8_0.gguf', TURKISH = 'turkish/neutts-backbone-q8_0.gguf';
const BYTES = {[MAIN]: 54083840, [DECODER]: 24452704, [ENCODER]: 49207712, [TURKISH]: 54085088}, setOf = (l) => (l === 'tr' ? 'tr' : 'main'), filesOf = (l) => [l === 'tr' ? TURKISH : MAIN, DECODER];
const here = new Set(), saved = new Set(), mb = (names) => Math.round(names.reduce((n, f) => n + BYTES[f], 0) / 1e6), missing = (names) => names.filter((f) => !here.has(f) && !saved.has(f)); // `here`: in the worker now; `saved`: in this browser
const offered = (names) => Boolean(assets?.model) && names.every((f) => !Object.keys(assets.files ?? {}).length || assets.files[f]);
// "Save locally" makes the worker keep the model in this browser's cache (worker.js, `fetchModel`). Here: is it there, may the
// browser clear it when space runs low (`firm` says no), did saving fail (`missed`), and the button that removes it.
// With the voice goes a copy of this page (`page`, by sw.js), so that a saved voice also works with no internet.
const CACHE = 'bloodtts-model-1', kept = {can: false, saved: false, firm: false, missed: false, page: false};
const keepPage = async () => { const r = await navigator.serviceWorker?.register('sw.js', {updateViaCache: 'none'}), w = r?.installing; if (w && !r.active) await new Promise((done) => { w.onstatechange = () => /activated|redundant/.test(w.state) && done(); }); };
const forgetPage = async () => { await (await navigator.serviceWorker?.getRegistration())?.unregister(); for (const k of await caches.keys()) if (k.startsWith('bloodtts-page-')) await caches.delete(k); }; // waits for a new version that is still arriving
const look = async () => {
  kept.can = await (async () => (await globalThis.caches?.has(CACHE)) !== undefined)().catch(() => false);
  const has = async (name) => { const hit = await caches.match(new URL(assets.model + name, location.href), {cacheName: CACHE}), want = assets.files?.[name]?.bytes; return hit && (!want || +hit.headers.get('content-length') === want); };
  saved.clear(); if (kept.can && assets.model) await Promise.all(Object.keys(BYTES).map(async (f) => { if (await has(f).catch(() => false)) saved.add(f); }));
  kept.saved = filesOf(lang).every((f) => saved.has(f));
  kept.page = saved.size > 0 && Boolean((await navigator.serviceWorker?.getRegistration().catch(() => null))?.active);
  kept.firm = saved.size > 0 && Boolean(await navigator.storage?.persisted?.().catch(() => false));
};
const opening = () => (!assets?.model ? '' : T[lang][kept.saved ? 'startKept' : !kept.can ? 'startNever' : $('save').checked ? 'start' : 'startOnce']);
const showKept = () => { const t = T[lang], busy = state === 'loading' || state === 'opening'; $('saving').hidden = !kept.can || kept.saved || !assets?.model || !(busy || state === 'cold'); $('save').disabled = busy; $('kept').hidden = busy || !(kept.saved || kept.missed); $('kept').querySelector('p').textContent = kept.missed ? t.missed : (kept.firm ? t.firm : t.kept)(mb([...saved])) + (kept.page ? t.off : ''); $('drop').textContent = t.drop; $('drop').hidden = !kept.saved; $('app').hidden = installed || !kept.can || !assets?.model; };
const label = (s, part = 0) => { go.querySelector('span').textContent = s; go.querySelector('i').style.transform = `scaleX(${part})`; };
const set = (s) => { state = s; const t = T[lang]; go.disabled = s === 'loading' || s === 'opening'; go.hidden = s === 'cold' && !assets?.model && !chosen; $('terms').hidden = s !== 'cold' || !assets?.model; $('voice').disabled = s !== 'ready' && s !== 'cold'; $('forget').hidden = !mine[$('voice').value] || s === 'making'; showKept(); if (modes.open) paintModes(); label({cold: missing(filesOf(lang)).length ? t.load(mb(missing(filesOf(lang)))) : t.loadKept, loading: t.loading, opening: t.opening, ready: t.speak, making: t.making, playing: t.stop}[s]); };

const draw = (now = Infinity) => {
  const r = devicePixelRatio || 1, w = wave.width = wave.clientWidth * r, h = wave.height = wave.clientHeight * r, c = wave.getContext('2d'), n = Math.max(24, Math.floor(wave.clientWidth / 14)), step = w / n;
  for (let i = 0; i < n; i++) {
    const a = Math.floor((i / n) * bars.length), v = bars.length ? Math.max(...bars.slice(a, Math.max(a + 1, Math.floor(((i + 1) / n) * bars.length)))) : 0, bh = Math.max(step * 0.62, v * h), u = (i + 0.5) / n;
    c.fillStyle = !bars.length ? '#cfd3d1' : u <= now ? (now < 1 && u > now - 1.2 / n ? '#0f7b4e' : '#161717') : '#cfd3d1'; c.fillRect(i * step, (h - bh) / 2, step * 0.62, bh);
  }
};
const loudness = (pcm) => { for (let i = 0; i < pcm.length; i += 480) { let m = 0; for (let k = i; k < Math.min(pcm.length, i + 480); k++) m = Math.max(m, Math.abs(pcm[k])); bars.push(Math.min(1, m / 22000)); } };
const edit = () => { read.hidden = true; document.body.classList.remove('reading'); };
const halt = () => { if (!playing) return; const p = playing; playing = null; p.node.onended = null; p.node.stop(); cancelAnimationFrame(p.raf); draw(); edit(); set('ready'); };

const play = async ({words, wav}) => {
  audio ??= new AudioContext(); await audio.resume();
  const sound = await audio.decodeAudioData(wav.buffer.slice(0)), node = audio.createBufferSource(); node.buffer = sound; node.connect(audio.destination);
  // The words come with their bytes in the text, so each one lights up in place, marks and spaces included.
  const bytes = new TextEncoder().encode(words.text), dec = new TextDecoder(); let at = 0; read.replaceChildren();
  const spans = words.words.map((w) => { const last = read.lastChild; if (w.src_begin < at && last?.tagName === 'B') return {el: last, w}; read.append(dec.decode(bytes.slice(at, w.src_begin))); const el = document.createElement('b'); el.textContent = dec.decode(bytes.slice(w.src_begin, w.src_end)); at = w.src_end; read.append(el); return {el, w}; });
  read.append(dec.decode(bytes.slice(at))); read.hidden = false; document.body.classList.add('reading'); set('playing');
  const t0 = audio.currentTime + 0.06; node.start(t0); playing = {node};
  const tick = () => { const t = audio.currentTime - t0 - (audio.outputLatency || 0); draw(t / sound.duration); spans.forEach(({el, w}) => { el.classList.toggle('said', t >= w.start_s); el.classList.toggle('now', t >= w.start_s && t < w.end_s); }); if (playing) playing.raf = requestAnimationFrame(tick); };
  node.onended = halt; tick();
};
const offer = (r) => { const t = T[lang], stem = 'bloodtts'; $('files').replaceChildren(...[[t.wav, 'wav', r.wav, 'audio/wav'], [t.srt, 'srt', r.srt, 'text/plain'], [t.json, 'json', JSON.stringify(r.words, null, 1), 'application/json']].map(([name, ext, data, type]) => { const a = document.createElement('a'); a.textContent = name; a.download = `${stem}.${ext}`; a.href = URL.createObjectURL(new Blob([data], {type})); return a; })); };

// After a failure: files that never opened are dropped, and the picker comes back, so a wrong file is not a dead end.
const fail = (s) => { if (/failed to fetch|load failed|networkerror|importing a module/i.test(s)) s = T[lang].net; if (state === 'loading' || state === 'opening') chosen = null; $('own').hidden = Boolean(assets.model); say(s, true); worker?.terminate(); worker = null; here.clear(); set('cold'); };

const boot = () => {
  flag = new SharedArrayBuffer(4); worker?.terminate(); here.clear(); worker = new Worker('worker.js', {type: 'module'}); lendMine();
  worker.onerror = () => fail(T[lang].lost);
  worker.onmessage = ({data: d}) => {
    const t = T[lang];
    if (d.type === 'progress') { const part = Math.min(1, d.got / total); label(`${t.loading} ${Math.min(99, Math.round(part * 100))}%`, part); cloning?.step(t.loading, part); }
    if (d.type === 'opening') { set('opening'); cloning?.step(t.opening, 1); }
    if (d.type === 'cloning') cloning?.step(t.cloning, 1);
    if (d.type === 'ready') { opened = d.set; settle(filesOf(d.set === 'tr' ? 'tr' : 'en')); window.bloodtts = {loadMs: d.ms, threads: threads = d.threads}; say(t.ready(threads)); set('ready'); }
    if (d.type === 'cloned') { opened = d.set; settle([...filesOf(d.set === 'tr' ? 'tr' : 'en'), ENCODER]); threads = d.threads; keepMine(d); }
    if (d.type === 'pcm') { loudness(new Int16Array(d.pcm.buffer, d.pcm.byteOffset, d.pcm.byteLength >> 1)); draw(); }
    if (d.type === 'spoken') { window.bloodtts = {...window.bloodtts, last: d.words}; if (d.stopped) return set('ready'); offer(d); const w = d.words; say(t.made(w.seconds.toFixed(1), (w.total_ms / 1000).toFixed(1))); bars = []; loudness(new Int16Array(d.wav.buffer, 44)); play(d); }
    if (d.type === 'problem' && d.from === 'clone') { const s = cloning; cloning = null; s.fail(/failed to fetch|load failed|networkerror/i.test(d.what) ? t.net : d.what); if (d.fatal) return fail(`${d.what}. ${t.lost}`); return set(opened === setOf(lang) ? 'ready' : 'cold'); }
    if (d.type === 'problem') { if (d.fatal) return fail(`${d.what}. ${t.lost}`); say(/no words?\b/.test(d.what) ? t.empty : d.what, true); set('ready'); }
  };
};
/** `names` are in the worker now, and perhaps in this browser: looks again at what was saved. */
const settle = (names) => { names.forEach((f) => here.add(f)); saving = saving.then(look).then(async () => { kept.missed = wanted && !kept.saved; showKept(); if (kept.missed) await forgetPage().catch(() => {}); }).catch(() => {}); };
const nameOf = (id) => mine[id]?.name ?? id[0].toUpperCase() + id.slice(1);
const fillVoices = (pick) => { const v = $('voice'), all = [...Object.keys(voices).filter((k) => voices[k].language === lang), ...Object.keys(mine).filter((k) => setOf(mine[k].language) === setOf(lang))]; v.replaceChildren(...all.map((k) => new Option(nameOf(k), k))); if (all.includes(pick)) v.value = pick; v.hidden = all.length < 2; $('forget').hidden = !mine[v.value]; };
let wanted = false, saving = Promise.resolve(), total = 1, threads = 1, cloning = null, opened = '';
const request = (type, names, more = {}) => {
  wanted = kept.can && !chosen && names.some((f) => !saved.has(f)) && ($('save').checked || saved.size > 0); kept.missed = false; if (!worker) boot();
  total = names.filter((f) => !here.has(f)).reduce((n, f) => n + BYTES[f], 0) || 1;
  if (wanted) saving = saving.then(keepPage).catch(() => {});
  if (wanted) navigator.storage?.persist?.().then(look).then(showKept).catch(() => {}); // asks the browser not to clear it by itself
  worker.postMessage({type, set: setOf(lang), modelUrl: assets.model, files: chosen, save: wanted, flag, ...more});
};
const start = () => { set('loading'); say(opening()); request('load', filesOf(lang)); };
go.onclick = () => {
  if (state === 'cold') return start();
  if (state === 'playing') return halt();
  if (state === 'making') { Atomics.store(new Int32Array(flag), 0, 1); return; }
  if (!text.value.trim()) return say(T[lang].empty, true);
  audio ??= new AudioContext(); audio.resume(); // inside the tap, or iOS keeps it silent
  $('files').replaceChildren(); bars = []; draw(); set('making'); worker.postMessage({type: 'speak', text: text.value, voice: $('voice').value, language: lang, live: true});
};
$('pick').onchange = (e) => { const f = [...e.target.files]; e.target.value = ''; const backbone = f.find((x) => /backbone/.test(x.name)), decoder = f.find((x) => /decoder/.test(x.name)); if (!backbone || !decoder) return say(T[lang].two, true); chosen = {[MAIN]: backbone, [DECODER]: decoder}; $('own').hidden = true; start(); };
$('save').onchange = () => say(opening());
$('drop').onclick = async () => { await caches.delete(CACHE); saving = saving.then(forgetPage).catch(() => {}); await look(); if (state === 'cold') set('cold'); else showKept(); say(T[lang].gone); go.focus(); };
// The installed app is this same page in a window of its own. Chrome and Edge hand us their install dialog; elsewhere the
// steps are in the browser's own menus, so the button spells them out. `standalone` is on navigator only on iPhone and iPad.
const hint = (k) => { $('how').dataset.k = k; $('how').textContent = T[lang][k]; };
let ask = null, installed = matchMedia('(display-mode: standalone)').matches || navigator.standalone === true;
addEventListener('beforeinstallprompt', (e) => { e.preventDefault(); ask = e; });
addEventListener('appinstalled', () => { ask = null; const cold = state === 'cold'; hint(cold || kept.saved ? 'got' : 'first'); $('get').hidden = true; if (cold && !kept.saved) { $('save').checked = true; start(); } });
$('get').onclick = () => { if (!ask) return hint('standalone' in navigator ? 'ios' : 'menu'); ask.prompt(); ask = null; };
text.oninput = () => { if (playing) halt(); };
const speakIn = async (l) => {
  const same = Object.values(T).some((t) => t.line === text.value) || !text.value, was = setOf(lang); lang = l; document.documentElement.lang = l; if (playing) halt();
  document.querySelectorAll('[data-t]').forEach((x) => { const k = x.dataset.t, [a, b] = T[l][k].split('{}'); x.textContent = a; if (b !== undefined) x.append(Object.assign(document.createElement('a'), {textContent: LINKS[k].text(), href: LINKS[k].href, target: '_blank', rel: 'noopener'}), b); });
  document.querySelectorAll('[data-label]').forEach((x) => x.setAttribute('aria-label', T[l][x.dataset.label])); document.querySelectorAll('.tongue').forEach((x) => { x.textContent = SAY[l].name; });
  if (same) text.value = T[l].line; text.lang = l; $('files').replaceChildren(); fillVoices(); hint($('how').dataset.k ?? 'why'); kept.saved = filesOf(l).every((f) => saved.has(f)); clone.speakIn(l);
  if (state === 'ready' && was !== setOf(l) && filesOf(l).every((f) => here.has(f) || saved.has(f))) return start(); // nothing to download, so it opens by itself
  if (state === 'ready' && was !== setOf(l)) state = 'cold'; else if (state === 'cold' && worker && filesOf(l).every((f) => here.has(f))) return start();
  set(state); if (state === 'cold') say(opening()); else if (state === 'ready') say(T[l].ready(threads));
};

// The globe: a button that grows into a screen of languages, where "Clone a voice" is one more card that does the same.
const rect = (el, within) => { const a = el.getBoundingClientRect(), b = within?.getBoundingClientRect() ?? {left: 0, top: 0}; return {x: a.left - b.left, y: a.top - b.top, w: a.width, h: a.height}; };
const small = matchMedia('(max-width: 640px)'), behind = ['header', 'main', 'footer'].map((s) => document.querySelector(`body > ${s}`));
const modes = cardToScreen({panel: $('modes'), grip: $('modes').querySelector('.grip'), card: () => rect($('globe')),
  room: () => { const g = rect($('globe')), W = document.documentElement.clientWidth, H = innerHeight; if (small.matches) return {x: 0, y: 0, w: W, h: H}; const w = Math.min(720, W - 40), h = Math.min(660, H - 40); return {x: Math.max(20, g.x + g.w - w), y: Math.max(20, Math.min(g.y, H - h - 20)), w, h}; },
  turned: (on) => { behind.forEach((x) => { x.inert = on; }); $('modes').inert = !on; $('globe').classList.toggle('lifted', true); $('globe').setAttribute('aria-expanded', on); if (on) { paintModes(); $('modes').focus({preventScroll: true}); } else { clone.leave(); if (document.activeElement === document.body || $('modes').contains(document.activeElement)) $('globe').focus({preventScroll: true}); } },
  rested: (on) => { if (!on && !studio.open) $('globe').classList.remove('lifted'); }});
// It fills the whole page, so it lives beside the globe's screen and not inside it. It closes into its card, or, once a voice is made, into the globe.
const studio = cardToScreen({panel: $('studio'), grip: $('studio').querySelector('.grip'), card: () => rect(modes.open ? $('cloneCard') : $('globe')), room: () => ({x: 0, y: 0, w: document.documentElement.clientWidth, h: innerHeight}),
  turned: (on) => { $('modes').inert = on || !modes.open; $('studio').inert = !on; $('cloneCard').classList.toggle('lifted', true); $('studio').classList.toggle('away', !on && !modes.open); if (on) $('studio').focus({preventScroll: true}); else { clone.leave(); (modes.open ? $('cloneCard') : $('globe')).focus({preventScroll: true}); } },
  rested: (on) => { if (on) return; document.documentElement.style.overflow = ''; $('cloneCard').classList.remove('lifted'); if (!modes.open) $('globe').classList.remove('lifted'); }});
const leaveAll = () => { modes.cut(); studio.hide(); };
const paintModes = () => {
  const t = T[lang], cost = (names) => { const m = missing(names); return names.every((f) => here.has(f)) ? t.on : m.length ? t.more(mb(m)) : t.saved; };
  document.querySelectorAll('[data-lang]').forEach((b) => { const l = b.dataset.lang, busy = ['loading', 'opening', 'making'].includes(state); b.setAttribute('aria-pressed', l === lang); b.disabled = busy; b.hidden = l === 'tr' && !offered(filesOf('tr')); b.querySelector('small').textContent = `${Object.keys(voices).filter((k) => voices[k].language === l).map(nameOf).join(', ')} · ${chosen && l !== 'tr' ? t.on : cost(filesOf(l))}`; });
  $('cloneCard').hidden = !offered([ENCODER]); $('cloneCard').disabled = ['loading', 'opening', 'making'].includes(state);
};
$('globe').onclick = () => modes.show(); $('shut').onclick = () => modes.hide(); $('cloneCard').onclick = () => { document.documentElement.style.overflow = 'hidden'; studio.show(); }; $('back').onclick = () => studio.hide(); $('dim').onclick = () => modes.hide();
document.querySelectorAll('[data-lang]').forEach((b) => { b.onclick = () => { modes.hide(); speakIn(b.dataset.lang); }; });
addEventListener('keydown', (e) => { if (e.key !== 'Escape' || !modes.open) return; e.preventDefault(); if (studio.open) studio.hide(); else modes.hide(); });

// Voices made here. A recording never leaves this device; the voice stays in this browser if its maker ticks that, until it is deleted.
const MINE = 'bloodtts-voices-1', mine = {}, at = (id) => new URL(`voices/mine/${id}`, location.href).href;
const recall = async () => { if (!(await caches.has(MINE))) return; const c = await caches.open(MINE); for (const k of await c.keys()) { const res = await c.match(k), v = JSON.parse(decodeURIComponent(res.headers.get('x-voice'))); mine[k.url.split('/').pop()] = {...v, mtv: new Uint8Array(await res.arrayBuffer())}; } };
const lendMine = () => { for (const [id, v] of Object.entries(mine)) worker.postMessage({type: 'own', id, voice: {language: v.language, transcript: v.transcript, mtv: v.mtv}}); };
const keepMine = async ({id, mtv, remarks}) => {
  const {name, language, transcript, keep} = cloning.voice, t = T[lang], word = [16, 1, 2, 4, 32, 64, 128].find((b) => remarks & b); cloning = null; mine[id] = {name, language, transcript, mtv};
  if (keep) await caches.open(MINE).then((c) => c.put(at(id), new Response(mtv, {headers: {'x-voice': encodeURIComponent(JSON.stringify({name, language, transcript}))}}))).catch(() => {});
  fillVoices(id); set('ready'); clone.done(); if (studio.open) leaveAll(); else modes.hide(); say(`${t.cloned(name)}${word ? ` ${t.remarks[word]}` : ''}`);
};
$('voice').onchange = () => { $('forget').hidden = !mine[$('voice').value]; };
$('forget').onclick = async () => { const id = $('voice').value, name = nameOf(id); delete mine[id]; worker?.postMessage({type: 'own', id}); fillVoices(); $('globe').focus(); await caches.open(MINE).then((c) => c.delete(at(id))).catch(() => {}); say(T[lang].forgotten(name)); };
const clone = (() => {
  let clip = null, rec = null, tape = null, raf = 0, l = 'en', script = '';
  const tell = (s, bad = false) => { $('told').textContent = s; $('told').classList.toggle('bad', bad); };
  const names = () => [...filesOf(lang), ENCODER], paint = () => { const t = T[lang], m = missing(names()); $('makeLabel').textContent = m.length ? t.makeGet(mb(m)) : t.make; $('recordLabel').textContent = rec ? t.recordStop : t.record; $('record').classList.toggle('on', Boolean(rec)); $('listen').hidden = !clip || Boolean(rec); $('listen').textContent = tape ? t.hush : t.listen; };
  const quiet = () => { if (tape) { tape.onended = null; tape.stop(); tape = null; } };
  const take = async (blob, edges) => { // to one channel; `edges` drops the taps on the button at both ends
    const sound = await (audio ??= new AudioContext()).decodeAudioData(await blob.arrayBuffer()), n = sound.length, one = new Float32Array(n);
    for (let c = 0; c < sound.numberOfChannels; c++) { const x = sound.getChannelData(c); for (let i = 0; i < n; i++) one[i] += x[i] / sound.numberOfChannels; }
    const cut = edges ? Math.round(sound.sampleRate * 0.15) : 0, samples = one.slice(cut, Math.max(cut, n - cut)), s = samples.length / sound.sampleRate, t = T[lang];
    if (s < 1) return tell(t.short, true); if (s > 20) return tell(t.long, true);
    clip = {samples, rate: sound.sampleRate}; tell(t.length(s.toFixed(1)));
  };
  const stop = () => { cancelAnimationFrame(raf); if (rec?.state === 'recording') rec.stop(); };
  $('record').onclick = async () => {
    if (rec) return stop();
    quiet(); audio ??= new AudioContext(); audio.resume(); let mic;
    try { mic = await navigator.mediaDevices.getUserMedia({audio: {channelCount: 1, echoCancellation: false, noiseSuppression: true, autoGainControl: true}}); } catch { return tell(T[lang].noMic, true); }
    if (!studio.open) return mic.getTracks().forEach((x) => x.stop());
    const heard = [], ear = audio.createAnalyser(), wave = new Float32Array(1024), from = audio.createMediaStreamSource(mic), t0 = performance.now(); from.connect(ear); clip = null;
    rec = new MediaRecorder(mic); rec.ondataavailable = (e) => heard.push(e.data);
    rec.onstop = async () => { mic.getTracks().forEach((x) => x.stop()); from.disconnect(); const type = rec.mimeType; rec = null; $('record').style.setProperty('--level', 0); await take(new Blob(heard, {type}), true).catch(() => tell(T[lang].noRead, true)); paint(); };
    rec.start(); paint();
    const tick = () => { const s = (performance.now() - t0) / 1000; ear.getFloatTimeDomainData(wave); $('record').style.setProperty('--level', Math.min(1, 3 * Math.max(...wave.map(Math.abs)))); tell(`${s.toFixed(1)} s`); if (s > 15) return stop(); raf = requestAnimationFrame(tick); }; tick();
  };
  $('clip').onchange = async (e) => { const f = e.target.files[0]; e.target.value = ''; if (!f) return; quiet(); clip = null; await take(f, false).catch(() => tell(T[lang].noRead, true)); if (clip && $('script').value === script) { $('script').value = ''; $('script').focus(); tell(T[lang].noWords); } paint(); };
  $('listen').onclick = () => { if (tape) { quiet(); return paint(); } audio.resume(); const b = audio.createBuffer(1, clip.samples.length, clip.rate); b.copyToChannel(clip.samples, 0); tape = audio.createBufferSource(); tape.buffer = b; tape.connect(audio.destination); tape.onended = () => { tape = null; paint(); }; tape.start(); paint(); };
  $('form').onsubmit = (e) => {
    e.preventDefault(); if (cloning) return; const t = T[lang], transcript = $('script').value.trim(), bad = (s, el) => { tell(s, true); el.focus(); };
    if (rec) stop(); if (!clip) return bad(t.noRecording, $('record')); if (!transcript) return bad(t.noWords, $('script')); if (!$('right').checked) return bad(t.noRight, $('right'));
    quiet(); const id = `mine-${Date.now().toString(36)}`, need = names(); set('loading'); busy(true);
    cloning = {voice: {name: $('called').value.trim() || t.mine, language: l, transcript, keep: $('keepVoice').checked}, step: (s, part) => { $('makeLabel').textContent = part < 1 ? `${s} ${Math.min(99, Math.round(part * 100))}%` : s; $('make').querySelector('i').style.transform = `scaleX(${part})`; }, fail: (s) => { busy(false); tell(s, true); }};
    cloning.step(t.loading, 0); request('clone', need, {id, samples: clip.samples, rate: clip.rate, transcript, language: l});
  };
  $('right').onchange = () => { if ($('told').classList.contains('bad')) tell(''); };
  const busy = (on) => { $('form').querySelectorAll('button, input, textarea').forEach((x) => { x.disabled = on; }); $('form').setAttribute('aria-busy', on); $('make').querySelector('i').style.transform = 'scaleX(0)'; paint(); };
  return {leave: () => { stop(); quiet(); paint(); }, done: () => { clip = null; busy(false); tell(''); $('right').checked = false; $('called').value = ''; $('script').value = script; },
    speakIn: (to) => { const old = script; l = to; script = SAY[to].read; if (!$('script').value || $('script').value === old) { $('script').value = script; $('script').lang = to; } $('called').placeholder = T[to].mine; tell(''); paint(); }};
})();
addEventListener('resize', () => draw());
assets = await fetch('assets.json').then((r) => r.json());
voices = assets.voices; await look(); await recall().catch(() => {}); if (lang === 'tr' && !offered(filesOf('tr'))) lang = 'en';
speakIn(lang); draw(); $('own').hidden = Boolean(assets.model);
if (!globalThis.crossOriginIsolated) { say(T[lang].old, true); go.disabled = $('globe').disabled = true; $('own').hidden = $('app').hidden = true; }
else if (saved.size) { if (!kept.page) saving = keepPage().catch(() => {}); if (installed && kept.saved) start(); } // the app opens ready to speak
