// The page: a line of type you can edit, which lights up word by word as BloodTTS speaks it. All the work is in worker.js.
const $ = (id) => document.getElementById(id), go = $('go'), text = $('text'), read = $('read'), note = $('note'), wave = $('wave');
const T = {
  en: {load: 'Load the voice, 79 MB', loading: 'Loading', opening: 'Opening', speak: 'Speak', making: 'Stop', stop: 'Stop', start: 'The model downloads once, then stays in this browser. Nothing you type is sent anywhere.', ready: (t) => `Ready, on ${t} thread${t > 1 ? 's' : ''} of your own processor. Change the line, then press Speak.`,
    made: (s, took) => `${s} s of speech, made in ${took} s on this device.`, line: 'Type a line. Your own computer reads it out loud.', wav: 'Audio', srt: 'Subtitles', json: 'Word times', empty: 'Type something first.',
    old: 'This browser can’t run it here: it needs WebAssembly threads and an isolated page. A current Chrome, Edge, Firefox or Safari will do.', lost: 'It stopped working and has to be loaded again.',
    own: 'This page doesn’t hand out the model. Accept Neuphonic’s terms at {}, download neutts-backbone-q8_0.gguf and neutts-decoder-q8_0.gguf, then choose both files here. They stay on your computer.', pick: 'Choose the two model files', two: 'Choose both files: the backbone and the decoder.',
    foot: 'Early, with limited environment testing. Speaks with NeuTTS Mini 1 by Neuphonic, under its own licence: commercial use only under US$1M in yearly revenue. Voice data: VCTK and FLEURS (CC BY 4.0). Canadian AI is a private company, not associated with the Government of Canada.', built: 'Built by {} in Montréal.', open: 'Canadian AI Open Source initiatives', terms: 'Loading it means you accept {}.', lic: 'Licences and credits'},
  fr: {load: 'Charger la voix, 79 Mo', loading: 'Chargement', opening: 'Ouverture', speak: 'Lire', making: 'Arrêter', stop: 'Arrêter', start: 'Le modèle se télécharge une seule fois, puis reste dans ce navigateur. Rien de ce que vous écrivez n’est envoyé.', ready: (t) => `Prêt, sur ${t} fil${t > 1 ? 's' : ''} de votre propre processeur. Changez la phrase, puis appuyez sur Lire.`,
    made: (s, took) => `${s} s de parole, en ${took} s sur cet appareil.`.replace(/(\d)\.(\d)/g, '$1,$2'), line: 'Écrivez une phrase. Votre ordinateur la lit à voix haute.', wav: 'Audio', srt: 'Sous-titres', json: 'Temps des mots', empty: 'Écrivez d’abord quelque chose.',
    old: 'Ce navigateur ne peut pas l’exécuter ici : il faut les fils WebAssembly et une page isolée. Une version récente de Chrome, Edge, Firefox ou Safari convient.', lost: 'Le programme s’est arrêté et doit être rechargé.',
    own: 'Cette page ne distribue pas le modèle. Acceptez les conditions de Neuphonic sur {}, téléchargez neutts-backbone-q8_0.gguf et neutts-decoder-q8_0.gguf, puis choisissez les deux fichiers ici. Ils restent sur votre ordinateur.', pick: 'Choisir les deux fichiers du modèle', two: 'Choisissez les deux fichiers : backbone et decoder.',
    foot: 'Version préliminaire, testée dans un nombre limité d’environnements. Parle avec NeuTTS Mini 1 de Neuphonic, sous sa propre licence : usage commercial seulement sous 1 M$ US de revenus annuels. Données vocales : VCTK et FLEURS (CC BY 4.0). Canadian AI est une entreprise privée, sans lien avec le gouvernement du Canada.', built: 'Conçu à Montréal par {}.', open: 'Initiatives à code source ouvert de Canadian AI', terms: 'En la chargeant, vous acceptez {}.', lic: 'Licences et crédits'},
};
const LINKS = {own: {en: 'huggingface.co', fr: 'huggingface.co', href: 'https://huggingface.co/neuphonic/neutts-mini-1'}, terms: {en: 'Neuphonic’s licence', fr: 'la licence de Neuphonic', href: 'neutts-licence.txt'}, built: {en: 'Canadian AI Solutions', fr: 'Canadian AI Solutions', href: 'https://canadian-ai.ca/'}};
let lang = navigator.language?.startsWith('fr') ? 'fr' : 'en', state = 'cold', worker, voices = {}, flag, assets, audio, playing, bars = [], chosen;
const BYTES = 78536544, say = (s, bad = false) => { note.textContent = s; note.classList.toggle('bad', bad); };
const label = (s, part = 0) => { go.querySelector('span').textContent = s; go.querySelector('i').style.transform = `scaleX(${part})`; };
const set = (s) => { state = s; const t = T[lang]; go.disabled = s === 'loading' || s === 'opening'; go.hidden = s === 'cold' && !assets?.model && !chosen; $('terms').hidden = s !== 'cold' || !assets?.model; $('voice').disabled = s !== 'ready'; label({cold: t.load, loading: t.loading, opening: t.opening, ready: t.speak, making: t.making, playing: t.stop}[s]); };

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
const fail = (s) => { if (state === 'loading' || state === 'opening') chosen = null; $('own').hidden = Boolean(assets.model); say(s, true); set('cold'); };

const boot = () => {
  flag = new SharedArrayBuffer(4); worker?.terminate(); worker = new Worker('worker.js', {type: 'module'});
  worker.onerror = () => fail(T[lang].lost);
  worker.onmessage = ({data: d}) => {
    const t = T[lang];
    if (d.type === 'progress') label(`${t.loading} ${Math.min(99, Math.round((d.got / BYTES) * 100))}%`, Math.min(1, d.got / BYTES));
    if (d.type === 'opening') set('opening');
    if (d.type === 'ready') { voices = d.voices; fillVoices(); say(t.ready(d.threads)); set('ready'); window.bloodtts = {loadMs: d.ms, threads: d.threads}; }
    if (d.type === 'pcm') { loudness(new Int16Array(d.pcm.buffer, d.pcm.byteOffset, d.pcm.byteLength >> 1)); draw(); }
    if (d.type === 'spoken') { window.bloodtts = {...window.bloodtts, last: d.words}; if (d.stopped) return set('ready'); offer(d); const w = d.words; say(t.made(w.seconds.toFixed(1), (w.total_ms / 1000).toFixed(1))); bars = []; loudness(new Int16Array(d.wav.buffer, 44)); play(d); }
    if (d.type === 'problem') { if (d.fatal) return fail(`${d.what}. ${t.lost}`); say(/no words?\b/.test(d.what) ? t.empty : d.what, true); set('ready'); }
  };
};
const fillVoices = () => { const v = $('voice'); v.replaceChildren(...Object.entries(voices).filter(([, x]) => x.language === lang).map(([k]) => new Option(k[0].toUpperCase() + k.slice(1), k))); v.hidden = v.options.length < 2; };
const start = () => { boot(); set('loading'); worker.postMessage({type: 'load', modelUrl: assets.model, files: chosen, flag}); };
go.onclick = () => {
  if (state === 'cold') return start();
  if (state === 'playing') return halt();
  if (state === 'making') { Atomics.store(new Int32Array(flag), 0, 1); return; }
  if (!text.value.trim()) return say(T[lang].empty, true);
  audio ??= new AudioContext(); audio.resume(); // inside the tap, or iOS keeps it silent
  $('files').replaceChildren(); bars = []; draw(); set('making'); worker.postMessage({type: 'speak', text: text.value, voice: $('voice').value, live: true});
};
$('pick').onchange = (e) => { const f = [...e.target.files]; e.target.value = ''; const backbone = f.find((x) => /backbone/.test(x.name)), decoder = f.find((x) => /decoder/.test(x.name)); if (!backbone || !decoder) return say(T[lang].two, true); chosen = {backbone, decoder}; $('own').hidden = true; start(); };
text.oninput = () => { if (playing) halt(); };
const speakIn = (l) => {
  const same = Object.values(T).some((t) => t.line === text.value) || !text.value; lang = l; document.documentElement.lang = l; if (playing) halt();
  document.querySelectorAll('[data-lang]').forEach((b) => b.setAttribute('aria-pressed', b.dataset.lang === l)); document.querySelectorAll('[data-t]').forEach((x) => { const [a, b] = T[l][x.dataset.t].split('{}'); x.textContent = a; if (b) x.append(Object.assign(document.createElement('a'), {textContent: LINKS[x.dataset.t][l], href: LINKS[x.dataset.t].href, target: '_blank', rel: 'noopener'}), b); });
  if (same) text.value = T[l].line; text.lang = l; $('files').replaceChildren(); fillVoices(); set(state); if (state === 'cold') say(assets?.model ? T[l].start : ''); 
};
document.querySelectorAll('[data-lang]').forEach((b) => { b.onclick = () => speakIn(b.dataset.lang); });
addEventListener('resize', () => draw());
assets = await fetch('assets.json').then((r) => r.json());
voices = assets.voices; speakIn(lang); draw(); $('own').hidden = Boolean(assets.model);
if (!globalThis.crossOriginIsolated) { say(T[lang].old, true); go.disabled = true; $('own').hidden = true; }
