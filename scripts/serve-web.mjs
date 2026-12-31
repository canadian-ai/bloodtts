#!/usr/bin/env node
// serve-web.mjs - serve dist/web on this machine, with the headers in web/page/_headers.
//   node scripts/serve-web.mjs [--port 4488] [--models <folder>]     with --models, /model/ serves your own copy of the weights
import fs from 'node:fs';
import http from 'node:http';
import path from 'node:path';
import {createHash} from 'node:crypto';
import {fileURLToPath} from 'node:url';
const opt = (k, d) => { const i = process.argv.indexOf(k); return i < 0 ? d : process.argv[i + 1]; };
const ROOT = path.join(path.dirname(fileURLToPath(import.meta.url)), '../dist/web'), MODELS = opt('--models', ''), PORT = +opt('--port', 4488);
const TYPES = {'.html': 'text/html; charset=utf-8', '.js': 'text/javascript', '.wasm': 'application/wasm', '.json': 'application/json', '.woff2': 'font/woff2', '.webmanifest': 'application/manifest+json', '.txt': 'text/plain; charset=utf-8', '.svg': 'image/svg+xml', '.png': 'image/png', '.ico': 'image/x-icon', '.mp4': 'video/mp4'};
// The same headers the live site sends, so what works here works there.
const HEAD = Object.fromEntries(fs.readFileSync(path.join(ROOT, '_headers'), 'utf8').split('\n').filter((l) => /^\s+\S/.test(l)).map((l) => { const i = l.indexOf(':'); return [l.slice(0, i).trim(), l.slice(i + 1).trim()]; }));
const OWN = MODELS && JSON.stringify({...JSON.parse(fs.readFileSync(path.join(ROOT, 'assets.json'))), model: 'model/', files: {}}); // points the page at your copy
http.createServer((req, res) => {
  const p = decodeURIComponent(new URL(req.url, 'http://x').pathname), model = /^\/model\/((?:turkish\/)?[\w.-]+\.gguf)$/.exec(p);
  const base = model && MODELS ? MODELS : ROOT, file = path.resolve(base, model && MODELS ? model[1] : p === '/' ? 'index.html' : `.${p}`);
  const head = {...HEAD, 'Cache-Control': 'no-cache'};
  if (!file.startsWith(path.resolve(base) + path.sep) || !fs.existsSync(file) || !fs.statSync(file).isFile()) { res.writeHead(404, head); return res.end('not found'); }
  if (MODELS && p === '/assets.json') { res.writeHead(200, {...head, 'Content-Type': TYPES['.json']}); return res.end(OWN); }
  if (MODELS && p === '/sw.js') { res.writeHead(200, {...head, 'Content-Type': TYPES['.js']}); return res.end(fs.readFileSync(file, 'utf8').replace(/("assets\.json":")[^"]+/, `$1sha256-${createHash('sha256').update(OWN).digest('base64')}`)); }
  res.writeHead(200, {...head, 'Content-Type': TYPES[path.extname(file)] ?? 'application/octet-stream', 'Content-Length': fs.statSync(file).size}); fs.createReadStream(file).pipe(res);
}).listen(PORT, '127.0.0.1', () => console.log(`http://localhost:${PORT}`));
