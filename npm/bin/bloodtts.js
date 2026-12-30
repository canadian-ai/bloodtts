#!/usr/bin/env node
'use strict';
require('../lib/launcher.js').main(process.argv.slice(2)).then(
  (code) => { process.exitCode = code; },
  (err) => { console.error(`bloodtts: ${err.message}`); process.exitCode = 1; },
);
