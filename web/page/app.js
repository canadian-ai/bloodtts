// The page: a line of type you can edit, which lights up word by word as BloodTTS speaks it. All the work is in worker.js.
const $ = (id) => document.getElementById(id), go = $('go'), text = $('text'), read = $('read'), note = $('note'), wave = $('wave');
const T = {
  en: {load: 'Load the voice, 79 MB', loading: 'Loading', opening: 'Opening', speak: 'Speak', making: 'Stop', stop: 'Stop', start: 'The model downloads once, then stays in this browser. Nothing you type is sent anywhere.', ready: (t) => `Ready, on ${t} thread${t > 1 ? 's' : ''} of your own processor. Change the line, then press Speak.`,
    made: (s, took) => `${s} s of speech, made in ${took} s on this device.`, line: 'Type a line. Your own computer reads it out loud.', wav: 'Audio', srt: 'Subtitles', json: 'Word times', empty: 'Type something first.',
    old: 'This browser can’t run it here: it needs WebAssembly threads and an isolated page. A current Chrome, Edge, Firefox or Safari will do.', lost: 'It stopped working and has to be loaded again.',
    own: 'This page doesn’t hand out the model. Accept Neuphonic’s terms at {}, download neutts-backbone-q8_0.gguf and neutts-decoder-q8_0.gguf, then choose both files here. They stay on your computer.', pick: 'Choose the two model files', two: 'Choose both files: the backbone and the decoder.',
    foot: 'Early, with limited environment testing. Speaks with NeuTTS Mini 1 by Neuphonic, under its own licence: commercial use only under US$1M in yearly revenue. Voice data: VCTK and FLEURS (CC BY 4.0). Canadian AI is a private company, not associated with the Government of Canada.', built: 'Built by {} in Montréal.', open: 'Canadian AI Open Source initiatives', terms: 'Loading it, or getting the app, means you accept {}.', lic: 'Licences and credits',
    loadKept: 'Load the saved voice', startKept: 'The voice is saved locally, so there is nothing to download. Nothing you type is sent anywhere.', startOnce: 'The voice downloads for this visit only. Nothing you type is sent anywhere.', startNever: 'This browser can’t save the model, so it downloads on each visit. Nothing you type is sent anywhere.',
    save: 'Save locally, so it doesn’t download again', kept: 'Voice saved locally, 79 MB. Your next visit won’t download it again, unless the browser clears it to free up space.', firm: 'Voice saved locally, 79 MB. It stays until you remove it.', missed: 'The voice couldn’t be saved here, so your next visit will download it again.', drop: 'Remove it', gone: 'Removed from this browser. The next load downloads it again.', off: ' It works with no internet.', net: 'Couldn’t download the voice. Check your internet connection, then try again.',
    get: 'Get the offline app', why: 'BloodTTS in its own window, with the voice saved. It works with no internet.', got: 'Installed. You’ll find BloodTTS with your other apps.', first: 'Installed. Open BloodTTS from your other apps and load the voice there once, while you’re online.',
    ios: 'Tap Share, then Add to Home Screen. Open BloodTTS from there and load the voice once, while you’re online. Can’t find it? Open this page in Safari.', menu: 'In your browser’s menu, choose Install or Add to Home Screen. In Safari on a Mac: File, then Add to Dock. Can’t find it? Open this page in Chrome, Edge or Safari.'},
  fr: {load: 'Charger la voix, 79 Mo', loading: 'Chargement', opening: 'Ouverture', speak: 'Lire', making: 'Arrêter', stop: 'Arrêter', start: 'Le modèle se télécharge une seule fois, puis reste dans ce navigateur. Rien de ce que vous écrivez n’est envoyé.', ready: (t) => `Prêt, sur ${t} fil${t > 1 ? 's' : ''} de votre propre processeur. Changez la phrase, puis appuyez sur Lire.`,
    made: (s, took) => `${s} s de parole, en ${took} s sur cet appareil.`.replace(/(\d)\.(\d)/g, '$1,$2'), line: 'Écrivez une phrase. Votre ordinateur la lit à voix haute.', wav: 'Audio', srt: 'Sous-titres', json: 'Temps des mots', empty: 'Écrivez d’abord quelque chose.',
    old: 'Ce navigateur ne peut pas l’exécuter ici : il faut les fils WebAssembly et une page isolée. Une version récente de Chrome, Edge, Firefox ou Safari convient.', lost: 'Le programme s’est arrêté et doit être rechargé.',
    own: 'Cette page ne distribue pas le modèle. Acceptez les conditions de Neuphonic sur {}, téléchargez neutts-backbone-q8_0.gguf et neutts-decoder-q8_0.gguf, puis choisissez les deux fichiers ici. Ils restent sur votre ordinateur.', pick: 'Choisir les deux fichiers du modèle', two: 'Choisissez les deux fichiers : backbone et decoder.',
    foot: 'Version préliminaire, testée dans un nombre limité d’environnements. Parle avec NeuTTS Mini 1 de Neuphonic, sous sa propre licence : usage commercial seulement sous 1 M$ US de revenus annuels. Données vocales : VCTK et FLEURS (CC BY 4.0). Canadian AI est une entreprise privée, sans lien avec le gouvernement du Canada.', built: 'Conçu à Montréal par {}.', open: 'Initiatives à code source ouvert de Canadian AI', terms: 'En la chargeant, ou en obtenant l’application, vous acceptez {}.', lic: 'Licences et crédits',
    loadKept: 'Charger la voix enregistrée', startKept: 'La voix est enregistrée localement : rien à télécharger. Rien de ce que vous écrivez n’est envoyé.', startOnce: 'La voix se télécharge pour cette visite seulement. Rien de ce que vous écrivez n’est envoyé.', startNever: 'Ce navigateur ne peut pas enregistrer le modèle : il se télécharge à chaque visite. Rien de ce que vous écrivez n’est envoyé.',
    save: 'Enregistrer la voix localement, pour ne pas la télécharger de nouveau', kept: 'Voix enregistrée localement, 79 Mo. Votre prochaine visite ne la téléchargera pas de nouveau, sauf si le navigateur l’efface pour libérer de l’espace.', firm: 'Voix enregistrée localement, 79 Mo. Elle reste jusqu’à ce que vous la retiriez.', missed: 'La voix n’a pas pu être enregistrée ici : votre prochaine visite la téléchargera de nouveau.', drop: 'La retirer', gone: 'Retirée de ce navigateur. Le prochain chargement la téléchargera de nouveau.', off: ' Elle fonctionne sans Internet.', net: 'La voix n’a pas pu être téléchargée. Vérifiez votre connexion Internet, puis réessayez.',
    get: 'Obtenir l’application hors ligne', why: 'BloodTTS dans sa propre fenêtre, avec la voix enregistrée. Elle fonctionne sans Internet.', got: 'Installée. BloodTTS se trouve avec vos autres applications.', first: 'Installée. Ouvrez BloodTTS parmi vos autres applications et chargez-y la voix une fois, pendant que vous êtes en ligne.',
    ios: 'Touchez Partager, puis Sur l’écran d’accueil. Ouvrez BloodTTS à partir de là et chargez la voix une fois, pendant que vous êtes en ligne. Vous ne le trouvez pas ? Ouvrez cette page dans Safari.', menu: 'Dans le menu de votre navigateur, choisissez Installer ou Ajouter à l’écran d’accueil. Dans Safari sur un Mac : Fichier, puis Ajouter au Dock. Vous ne le trouvez pas ? Ouvrez cette page dans Chrome, Edge ou Safari.'},
};
const LINKS = {own: {en: 'huggingface.co', fr: 'huggingface.co', href: 'https://huggingface.co/neuphonic/neutts-mini-1'}, terms: {en: 'Neuphonic’s licence', fr: 'la licence de Neuphonic', href: 'neutts-licence.txt'}, built: {en: 'Canadian AI Solutions', fr: 'Canadian AI Solutions', href: 'https://canadian-ai.ca/'}};
let lang = navigator.language?.startsWith('fr') ? 'fr' : 'en', state = 'cold', worker, voices = {}, flag, assets, audio, playing, bars = [], chosen;
const BYTES = 78536544, say = (s, bad = false) => { note.textContent = s; note.classList.toggle('bad', bad); };
// "Save locally" makes the worker keep the model in this browser's cache (worker.js, `fetchModel`). Here: is it there, may the
// browser clear it when space runs low (`firm` says no), did saving fail (`missed`), and the button that removes it.
// With the voice goes a copy of this page (`page`, by sw.js), so that a saved voice also works with no internet.
const CACHE = 'bloodtts-model-1', MODEL = ['neutts-backbone-q8_0.gguf', 'neutts-decoder-q8_0.gguf'], kept = {can: false, saved: false, firm: false, missed: false, page: false};
const keepPage = async () => { const r = await navigator.serviceWorker?.register('sw.js', {updateViaCache: 'none'}), w = r?.installing; if (w && !r.active) await new Promise((done) => { w.onstatechange = () => /activated|redundant/.test(w.state) && done(); }); };
const forgetPage = async () => { await (await navigator.serviceWorker?.getRegistration())?.unregister(); for (const k of await caches.keys()) if (k.startsWith('bloodtts-page-')) await caches.delete(k); }; // waits for a new version that is still arriving
const look = async () => {
  kept.can = await (async () => (await globalThis.caches?.has(CACHE)) !== undefined)().catch(() => false);
  const has = async (name) => { const hit = await caches.match(new URL(assets.model + name, location.href), {cacheName: CACHE}), want = assets.files?.[name]?.bytes; return hit && (!want || +hit.headers.get('content-length') === want); };
  kept.saved = kept.can && Boolean(assets.model) && (await Promise.all(MODEL.map(has)).catch(() => [false])).every(Boolean);
  kept.page = kept.saved && Boolean((await navigator.serviceWorker?.getRegistration().catch(() => null))?.active);
  kept.firm = kept.saved && Boolean(await navigator.storage?.persisted?.().catch(() => false));
};
const opening = () => (!assets?.model ? '' : T[lang][kept.saved ? 'startKept' : !kept.can ? 'startNever' : $('save').checked ? 'start' : 'startOnce']);
const showKept = () => { const t = T[lang], busy = state === 'loading' || state === 'opening'; $('saving').hidden = !kept.can || kept.saved || !assets?.model || !(busy || state === 'cold'); $('save').disabled = busy; $('kept').hidden = busy || !(kept.saved || kept.missed); $('kept').querySelector('p').textContent = kept.missed ? t.missed : (kept.firm ? t.firm : t.kept) + (kept.page ? t.off : ''); $('drop').textContent = t.drop; $('drop').hidden = !kept.saved; $('app').hidden = installed || !kept.can || !assets?.model; };
const label = (s, part = 0) => { go.querySelector('span').textContent = s; go.querySelector('i').style.transform = `scaleX(${part})`; };
const set = (s) => { state = s; const t = T[lang]; go.disabled = s === 'loading' || s === 'opening'; go.hidden = s === 'cold' && !assets?.model && !chosen; $('terms').hidden = s !== 'cold' || !assets?.model; $('voice').disabled = s !== 'ready'; showKept(); label({cold: kept.saved ? t.loadKept : t.load, loading: t.loading, opening: t.opening, ready: t.speak, making: t.making, playing: t.stop}[s]); };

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
const fail = (s) => { if (/failed to fetch|load failed|networkerror|importing a module/i.test(s)) s = T[lang].net; if (state === 'loading' || state === 'opening') chosen = null; $('own').hidden = Boolean(assets.model); say(s, true); set('cold'); };

const boot = () => {
  flag = new SharedArrayBuffer(4); worker?.terminate(); worker = new Worker('worker.js', {type: 'module'});
  worker.onerror = () => fail(T[lang].lost);
  worker.onmessage = ({data: d}) => {
    const t = T[lang];
    if (d.type === 'progress') label(`${t.loading} ${Math.min(99, Math.round((d.got / BYTES) * 100))}%`, Math.min(1, d.got / BYTES));
    if (d.type === 'opening') set('opening');
    if (d.type === 'ready') { voices = d.voices; fillVoices(); say(t.ready(d.threads)); set('ready'); saving.then(look).then(async () => { kept.missed = wanted && !kept.saved; showKept(); if (kept.missed) saving = forgetPage().catch(() => {}); }); window.bloodtts = {loadMs: d.ms, threads: d.threads}; }
    if (d.type === 'pcm') { loudness(new Int16Array(d.pcm.buffer, d.pcm.byteOffset, d.pcm.byteLength >> 1)); draw(); }
    if (d.type === 'spoken') { window.bloodtts = {...window.bloodtts, last: d.words}; if (d.stopped) return set('ready'); offer(d); const w = d.words; say(t.made(w.seconds.toFixed(1), (w.total_ms / 1000).toFixed(1))); bars = []; loudness(new Int16Array(d.wav.buffer, 44)); play(d); }
    if (d.type === 'problem') { if (d.fatal) return fail(`${d.what}. ${t.lost}`); say(/no words?\b/.test(d.what) ? t.empty : d.what, true); set('ready'); }
  };
};
const fillVoices = () => { const v = $('voice'); v.replaceChildren(...Object.entries(voices).filter(([, x]) => x.language === lang).map(([k]) => new Option(k[0].toUpperCase() + k.slice(1), k))); v.hidden = v.options.length < 2; };
let wanted = false, saving = Promise.resolve();
const start = () => {
  wanted = kept.can && !kept.saved && !chosen && $('save').checked; kept.missed = false; boot(); set('loading'); say(opening());
  if (wanted) saving = saving.then(keepPage).catch(() => {});
  if (wanted) navigator.storage?.persist?.().then(look).then(showKept).catch(() => {}); // asks the browser not to clear it by itself
  worker.postMessage({type: 'load', modelUrl: assets.model, files: chosen, save: wanted, flag});
};
go.onclick = () => {
  if (state === 'cold') return start();
  if (state === 'playing') return halt();
  if (state === 'making') { Atomics.store(new Int32Array(flag), 0, 1); return; }
  if (!text.value.trim()) return say(T[lang].empty, true);
  audio ??= new AudioContext(); audio.resume(); // inside the tap, or iOS keeps it silent
  $('files').replaceChildren(); bars = []; draw(); set('making'); worker.postMessage({type: 'speak', text: text.value, voice: $('voice').value, live: true});
};
$('pick').onchange = (e) => { const f = [...e.target.files]; e.target.value = ''; const backbone = f.find((x) => /backbone/.test(x.name)), decoder = f.find((x) => /decoder/.test(x.name)); if (!backbone || !decoder) return say(T[lang].two, true); chosen = {backbone, decoder}; $('own').hidden = true; start(); };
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
const speakIn = (l) => {
  const same = Object.values(T).some((t) => t.line === text.value) || !text.value; lang = l; document.documentElement.lang = l; if (playing) halt();
  document.querySelectorAll('[data-lang]').forEach((b) => b.setAttribute('aria-pressed', b.dataset.lang === l)); document.querySelectorAll('[data-t]').forEach((x) => { const [a, b] = T[l][x.dataset.t].split('{}'); x.textContent = a; if (b) x.append(Object.assign(document.createElement('a'), {textContent: LINKS[x.dataset.t][l], href: LINKS[x.dataset.t].href, target: '_blank', rel: 'noopener'}), b); });
  if (same) text.value = T[l].line; text.lang = l; $('files').replaceChildren(); fillVoices(); hint($('how').dataset.k ?? 'why'); set(state); if (state === 'cold') say(opening());
};
document.querySelectorAll('[data-lang]').forEach((b) => { b.onclick = () => speakIn(b.dataset.lang); });
addEventListener('resize', () => draw());
assets = await fetch('assets.json').then((r) => r.json());
voices = assets.voices; await look(); speakIn(lang); draw(); $('own').hidden = Boolean(assets.model);
if (!globalThis.crossOriginIsolated) { say(T[lang].old, true); go.disabled = true; $('own').hidden = $('app').hidden = true; }
else if (kept.saved) { if (!kept.page) saving = keepPage().catch(() => {}); if (installed) start(); } // the app opens ready to speak
