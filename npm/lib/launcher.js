'use strict';
// The npm launcher: finds the native bloodtts program, remembers where your model files are, and adds three
// commands of its own: setup, serve (a localhost endpoint) and mcp (a Model Context Protocol server on stdio).
// No dependencies. It never downloads model files and never reads a token.
const fs = require('fs');
const os = require('os');
const path = require('path');
const crypto = require('crypto');
const { spawn } = require('child_process');

const ROOT = path.join(__dirname, '..');
const CONFIG_DIR = process.env.BLOODTTS_CONFIG_DIR || path.join(process.env.XDG_CONFIG_HOME || path.join(os.homedir(), '.config'), 'bloodtts');
const CONFIG = path.join(CONFIG_DIR, 'config.json');
const MODEL_FILES = ['neutts-backbone-q8_0.gguf', 'neutts-decoder-q8_0.gguf'];
const MODEL_PAGE = 'https://huggingface.co/neuphonic/neutts-mini-1';
const LIMITS = { textBytes: 20000, queued: 4, seconds: 600, kept: 16 };

function nativeBinary() {
  const tried = [
    process.env.BLOODTTS_BIN,
    path.join(ROOT, 'vendor', `${process.platform}-${process.arch}`, 'bloodtts'),
    path.join(ROOT, '..', 'dist', 'bloodtts'),
  ].filter(Boolean);
  const found = tried.find((p) => fs.existsSync(p));
  if (!found) throw new Error(`no bloodtts program for ${process.platform}-${process.arch}. Looked in: ${tried.join(', ')}`);
  return found;
}

function readConfig() {
  try { return JSON.parse(fs.readFileSync(CONFIG, 'utf8')); } catch { return {}; }
}

// What the native program is told: your own environment wins over the saved setup.
function nativeEnv() {
  const c = readConfig();
  const env = { ...process.env, DO_NOT_TRACK: '1', NEUTTS_TELEMETRY: '0' };
  if (c.models && !env.BLOODTTS_MODELS) env.BLOODTTS_MODELS = c.models;
  if (c.voices && !env.BLOODTTS_VOICES) env.BLOODTTS_VOICES = c.voices;
  if (c.data && !env.BLOODTTS_DATA) env.BLOODTTS_DATA = c.data;
  return env;
}

function sha256(file) {
  const h = crypto.createHash('sha256');
  const fd = fs.openSync(file, 'r');
  const buf = Buffer.alloc(1 << 20);
  for (let n; (n = fs.readSync(fd, buf, 0, buf.length)) > 0;) h.update(buf.subarray(0, n));
  fs.closeSync(fd);
  return h.digest('hex');
}

function option(args, name) {
  const i = args.indexOf(`--${name}`);
  return i >= 0 && i + 1 < args.length ? args[i + 1] : undefined;
}

// Runs the native program. Resolves with { code, stdout, stderr }; kill() stops it.
function run(args, { capture = true } = {}) {
  const child = spawn(nativeBinary(), args, { env: nativeEnv(), stdio: capture ? ['ignore', 'pipe', 'pipe'] : 'inherit' });
  let stdout = '', stderr = '';
  if (capture) {
    child.stdout.on('data', (d) => { stdout += d; });
    child.stderr.on('data', (d) => { stderr += d; });
  }
  const done = new Promise((resolve, reject) => {
    child.on('error', reject);
    child.on('close', (code, signal) => resolve({ code: code === null ? 1 : code, signal, stdout, stderr: stderr.trim() }));
  });
  done.kill = () => child.kill('SIGTERM');
  return done;
}

const SETUP_HELP = `bloodtts setup --models <folder> --voices <folder> [--data <folder>]

BloodTTS does not come with a speech model and will not download one for you.
NeuTTS Mini 1 is Neuphonic's, under the NeuTTS Open License v1.1, and each person accepts its terms themselves:

  1. Accept the terms at ${MODEL_PAGE} with your own Hugging Face account.
  2. Download the model files to a folder of your own with Neuphonic's script
     (runtime/scripts/get_models.sh --cpu-only <folder> in github.com/neuphonic/neutts).
  3. Run this command with that folder, a folder of voices (.mtv files with voices.json), and, if it is not
     inside the models folder, the engine's data folder (neutts-data).

It checks the files, saves the three paths in ${CONFIG} and changes nothing else.
Commercial use of NeuTTS and of the audio it makes is licensed only under US$1M annual revenue.`;

async function setup(args) {
  const models = option(args, 'models'), voices = option(args, 'voices'), data = option(args, 'data');
  if (!models || !voices || args.includes('--help')) { console.log(SETUP_HELP); return models && voices ? 0 : 2; }
  for (const f of MODEL_FILES) {
    if (!fs.existsSync(path.join(models, f))) { console.error(`bloodtts: no ${f} in ${models}\n\n${SETUP_HELP}`); return 1; }
  }
  if (!fs.existsSync(path.join(voices, 'voices.json'))) { console.error(`bloodtts: no voices.json in ${voices}`); return 1; }
  // Check against upstream's own list when it is there. No list means the files are used as they are, and we say so.
  const sums = path.join(models, 'SHA256SUMS');
  let verified = 'not checked: no SHA256SUMS beside the files';
  if (fs.existsSync(sums)) {
    const want = Object.fromEntries(fs.readFileSync(sums, 'utf8').split('\n').filter(Boolean).map((l) => l.trim().split(/\s+\*?/).reverse()));
    for (const f of MODEL_FILES) {
      if (want[f] && want[f] !== sha256(path.join(models, f))) { console.error(`bloodtts: ${f} does not match SHA256SUMS: download it again`); return 1; }
    }
    verified = 'match SHA256SUMS';
  }
  const saved = { models: path.resolve(models), voices: path.resolve(voices), ...(data ? { data: path.resolve(data) } : {}) };
  fs.mkdirSync(CONFIG_DIR, { recursive: true });
  fs.writeFileSync(CONFIG, JSON.stringify(saved, null, 2) + '\n');
  const check = await run(['check']);
  if (check.code !== 0) { fs.rmSync(CONFIG, { force: true }); console.error(`bloodtts: ${check.stderr.replace(/^bloodtts: /, '')}\nNothing was saved.`); return 1; }
  console.log(`${check.stdout.trim()}\nmodel files: ${verified}\nsaved: ${CONFIG}`);
  return 0;
}

function uninstall() {
  const had = fs.existsSync(CONFIG);
  fs.rmSync(CONFIG_DIR, { recursive: true, force: true });
  console.log(`${had ? `removed ${CONFIG_DIR}` : 'no saved setup to remove'}.
Your model files and voices were not touched: delete those folders yourself if you no longer want them.
To remove the program: npm uninstall -g @canadian-ai/bloodtts`);
  return 0;
}

// ---- one synthesis at a time, a short queue behind it, a time limit, and a way to stop it
class Speaker {
  constructor() {
    this.dir = fs.mkdtempSync(path.join(os.tmpdir(), 'bloodtts-'));
    this.busy = Promise.resolve();
    this.waiting = 0;
    this.kept = [];
    this.running = new Map();
  }

  // Resolves with { id, dir, summary } or rejects with an Error that has .status (for HTTP) and .message.
  speak({ text, lang = 'en', voice, seed, outDir }, id = crypto.randomUUID()) {
    const fail = (status, message) => Object.assign(new Error(message), { status });
    if (typeof text !== 'string' || !text.trim()) return Promise.reject(fail(400, 'text is required'));
    if (Buffer.byteLength(text) > LIMITS.textBytes) return Promise.reject(fail(413, `text is over ${LIMITS.textBytes} bytes: split it`));
    if (!/^[a-z]{2}(-[A-Z]{2})?$/.test(lang)) return Promise.reject(fail(400, 'lang is a code such as en or fr'));
    if (voice !== undefined && !/^[A-Za-z0-9_-]{1,40}$/.test(voice)) return Promise.reject(fail(400, 'voice is a voice name'));
    if (seed !== undefined && !Number.isSafeInteger(seed)) return Promise.reject(fail(400, 'seed is a whole number'));
    if (this.waiting >= LIMITS.queued) return Promise.reject(fail(429, 'busy: too many requests are waiting'));
    this.waiting++;
    const entry = { cancelled: false, job: null };
    this.running.set(id, entry);
    const turn = this.busy.then(async () => {
      if (entry.cancelled) throw fail(499, 'cancelled');
      const dir = outDir || path.join(this.dir, id);
      fs.mkdirSync(dir, { recursive: true });
      const script = path.join(dir, 'script.txt');
      fs.writeFileSync(script, text);
      const args = ['render', '--script', script, '--out-dir', dir, '--lang', lang];
      if (voice) args.push('--voice', voice);
      if (seed !== undefined) args.push('--seed', String(seed));
      entry.job = run(args);
      const timer = setTimeout(() => { entry.timedOut = true; entry.job.kill(); }, LIMITS.seconds * 1000);
      const result = await entry.job.finally(() => clearTimeout(timer));
      if (entry.cancelled) throw fail(499, 'cancelled');
      if (entry.timedOut) throw fail(504, `stopped after ${LIMITS.seconds} s`);
      if (result.code !== 0) throw fail(result.code === 2 ? 400 : 422, result.stderr.replace(/^bloodtts: /, '') || 'synthesis failed');
      if (!outDir) {
        this.kept.push(id);
        while (this.kept.length > LIMITS.kept) fs.rmSync(path.join(this.dir, this.kept.shift()), { recursive: true, force: true });
      }
      return { id, dir, summary: result.stderr.split('\n').pop() };
    });
    const settle = () => { this.waiting--; this.running.delete(id); };
    this.busy = turn.then(settle, settle);
    turn.catch((e) => { if (!outDir && e.status) fs.rmSync(path.join(this.dir, id), { recursive: true, force: true }); });
    return turn;
  }

  cancel(id) {
    const entry = this.running.get(id);
    if (!entry) return false;
    entry.cancelled = true;
    if (entry.job) entry.job.kill();
    return true;
  }

  close() {
    for (const id of this.running.keys()) this.cancel(id);
    fs.rmSync(this.dir, { recursive: true, force: true });
  }
}

function resultJson(r) {
  const words = JSON.parse(fs.readFileSync(path.join(r.dir, 'narration.words.json'), 'utf8'));
  return { id: r.id, stub: words.stub, engine: words.engine, licence: words.licence, commercial_note: words.commercial_note,
    language: words.language, voice: words.voice, seconds: words.seconds, words: words.words,
    srt: fs.readFileSync(path.join(r.dir, 'narration.srt'), 'utf8') };
}

// ---- serve: a speech endpoint on this machine only
async function serve(args) {
  const http = require('http');
  const port = Number(option(args, 'port') || process.env.BLOODTTS_PORT || 4477);
  const speaker = new Speaker();
  const send = (res, status, body, type = 'application/json') => {
    const data = Buffer.isBuffer(body) ? body : Buffer.from(typeof body === 'string' ? body : JSON.stringify(body) + '\n');
    res.writeHead(status, { 'content-type': type, 'content-length': data.length, 'cache-control': 'no-store' });
    res.end(data);
  };
  const server = http.createServer(async (req, res) => {
    try {
      const url = new URL(req.url, 'http://localhost');
      // Pages in a browser can reach localhost. Only answer callers that name this server, and never cross-origin.
      const host = (req.headers.host || '').replace(/:\d+$/, '');
      if (!['127.0.0.1', 'localhost', '[::1]'].includes(host) || req.headers.origin) return send(res, 403, { error: 'local callers only' });
      if (req.method === 'GET' && url.pathname === '/healthz') return send(res, 200, { ok: true });
      if (req.method === 'GET' && url.pathname === '/v1/info') {
        const info = await run(['info']);
        return info.code === 0 ? send(res, 200, info.stdout) : send(res, 500, { error: info.stderr });
      }
      const file = url.pathname.match(/^\/v1\/speech\/([0-9a-f-]{36})\/(audio\.wav|captions\.srt|words\.json)$/);
      if (req.method === 'GET' && file) {
        const name = { 'audio.wav': 'narration.wav', 'captions.srt': 'narration.srt', 'words.json': 'narration.words.json' }[file[2]];
        const p = path.join(speaker.dir, file[1], name);
        if (!fs.existsSync(p)) return send(res, 404, { error: 'no such speech (only the last few are kept)' });
        return send(res, 200, fs.readFileSync(p), file[2].endsWith('.wav') ? 'audio/wav' : file[2].endsWith('.srt') ? 'text/plain; charset=utf-8' : 'application/json');
      }
      const one = url.pathname.match(/^\/v1\/speech\/([0-9a-f-]{36})$/);
      if (req.method === 'DELETE' && one) return send(res, speaker.cancel(one[1]) ? 202 : 404, { cancelled: speaker.running.has(one[1]) });
      if (req.method === 'POST' && url.pathname === '/v1/speech') {
        if (!/^application\/json/.test(req.headers['content-type'] || '')) return send(res, 415, { error: 'send application/json' });
        let body = '';
        for await (const chunk of req) {
          body += chunk;
          if (body.length > LIMITS.textBytes * 2) return send(res, 413, { error: 'request too large' });
        }
        let input;
        try { input = JSON.parse(body); } catch { return send(res, 400, { error: 'the body is not JSON' }); }
        const id = crypto.randomUUID();
        res.on('close', () => { if (!res.writableEnded) speaker.cancel(id); });   // the caller left: stop working
        const r = await speaker.speak({ text: input.text, lang: input.lang, voice: input.voice, seed: input.seed }, id);
        return send(res, 200, { ...resultJson(r), audio: `/v1/speech/${r.id}/audio.wav`, captions: `/v1/speech/${r.id}/captions.srt` });
      }
      return send(res, 404, { error: 'not found' });
    } catch (e) {
      if (!res.headersSent) send(res, e.status && e.status !== 499 ? e.status : 500, { error: e.message });
    }
  });
  await new Promise((resolve, reject) => { server.once('error', reject); server.listen(port, '127.0.0.1', resolve); });
  console.error(`bloodtts: listening on http://127.0.0.1:${server.address().port} (this machine only). Ctrl-C to stop.`);
  await new Promise((resolve) => { for (const s of ['SIGINT', 'SIGTERM']) process.once(s, resolve); });
  speaker.close();
  server.close();
  return 0;
}

// ---- mcp: tools for an agent, over stdio (JSON-RPC 2.0, one message per line)
const TOOLS = [
  { name: 'speak', description: 'Speak text on this machine. Writes narration.wav, narration.words.json (word timings), narration.srt and narration.cues.blood into out_dir and returns their paths. Long text is split and stitched. Output marked stub:true is test tones, not speech.',
    inputSchema: { type: 'object', required: ['text', 'out_dir'], properties: {
      text: { type: 'string', description: `The text to speak, at most ${LIMITS.textBytes} bytes.` },
      out_dir: { type: 'string', description: 'An absolute folder to write into. It is created if missing.' },
      lang: { type: 'string', description: 'Language code: en, fr, es or tr (Turkish needs a model of its own). Default en.' },
      voice: { type: 'string', description: 'A voice name from the voices folder. Default: arthur (en), camille (fr), javier (es), elif (tr).' },
      seed: { type: 'integer', description: 'The same seed gives the same audio on the same machine. Default 1.' } } } },
  { name: 'info', description: 'The speech engine in use: its version, limits, licence and whether it is the test stand-in.',
    inputSchema: { type: 'object', properties: {} } },
];

async function mcp() {
  const speaker = new Speaker();
  const inFlight = new Map();
  const write = (msg) => process.stdout.write(JSON.stringify({ jsonrpc: '2.0', ...msg }) + '\n');
  const text = (t, isError = false) => ({ content: [{ type: 'text', text: t }], isError });
  async function call(id, name, a = {}) {
    if (name === 'info') {
      const r = await run(['info']);
      return r.code === 0 ? text(r.stdout) : text(r.stderr, true);
    }
    if (name !== 'speak') throw Object.assign(new Error(`unknown tool: ${name}`), { code: -32602 });
    if (typeof a.out_dir !== 'string' || !path.isAbsolute(a.out_dir)) return text('out_dir must be an absolute folder path', true);
    const key = crypto.randomUUID();
    inFlight.set(id, key);
    try {
      const r = await speaker.speak({ text: a.text, lang: a.lang, voice: a.voice, seed: a.seed, outDir: a.out_dir }, key);
      const j = resultJson(r);
      return text(JSON.stringify({ stub: j.stub, engine: j.engine, licence: j.licence, commercial_note: j.commercial_note,
        language: j.language, voice: j.voice, seconds: j.seconds, word_count: j.words.length,
        files: Object.fromEntries(['wav', 'words.json', 'srt', 'cues.blood'].map((e) => [e, path.join(r.dir, `narration.${e}`)])) }, null, 2));
    } catch (e) {
      return text(e.message, true);
    } finally {
      inFlight.delete(id);
    }
  }
  const pending = new Set();
  let buffer = '';
  process.stdin.setEncoding('utf8');
  for await (const chunk of process.stdin) {
    buffer += chunk;
    if (buffer.length > LIMITS.textBytes * 4) { buffer = ''; write({ id: null, error: { code: -32600, message: 'message too large' } }); continue; }
    for (let nl; (nl = buffer.indexOf('\n')) >= 0;) {
      const line = buffer.slice(0, nl).trim();
      buffer = buffer.slice(nl + 1);
      if (!line) continue;
      let m;
      try { m = JSON.parse(line); } catch { write({ id: null, error: { code: -32700, message: 'parse error' } }); continue; }
      if (m.method === 'notifications/cancelled') { const key = inFlight.get(m.params && m.params.requestId); if (key) speaker.cancel(key); continue; }
      if (m.id === undefined) continue;   // other notifications need no answer
      if (m.method === 'initialize') {
        write({ id: m.id, result: { protocolVersion: (m.params && m.params.protocolVersion) || '2025-06-18', capabilities: { tools: {} },
          serverInfo: { name: 'bloodtts', version: require('../package.json').version } } });
      } else if (m.method === 'ping') {
        write({ id: m.id, result: {} });
      } else if (m.method === 'tools/list') {
        write({ id: m.id, result: { tools: TOOLS } });
      } else if (m.method === 'tools/call') {
        const p = call(m.id, m.params && m.params.name, m.params && m.params.arguments)
          .then((result) => write({ id: m.id, result }), (e) => write({ id: m.id, error: { code: e.code || -32603, message: e.message } }));
        pending.add(p);
        p.finally(() => pending.delete(p));
      } else {
        write({ id: m.id, error: { code: -32601, message: `unknown method: ${m.method}` } });
      }
    }
  }
  await Promise.all(pending);
  speaker.close();
  return 0;
}

async function main(args) {
  const command = args[0];
  if (command === 'setup') return setup(args.slice(1));
  if (command === 'uninstall') return uninstall();
  if (command === 'serve') return serve(args.slice(1));
  if (command === 'mcp') return mcp();
  if (!command || command === '--help' || command === '-h' || command === 'help') {
    const r = await run(['--help']);
    process.stdout.write(`${r.stdout}
From the npm launcher:
  bloodtts setup --models DIR --voices DIR   check your model files and remember where they are
  bloodtts serve [--port 4477]               a speech endpoint on this machine only
  bloodtts mcp                               tools for an agent, over stdio
  bloodtts uninstall                         forget the saved setup
`);
    return command ? 0 : 2;
  }
  const r = await run(args, { capture: false });
  return r.signal ? 1 : r.code;
}

module.exports = { main, LIMITS };
