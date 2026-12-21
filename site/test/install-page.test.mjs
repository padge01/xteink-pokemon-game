import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import test from 'node:test';

const installPage = readFileSync(new URL('../install.html', import.meta.url), 'utf8');

test('full install tells users to extract the package before copying it', () => {
  assert.match(installPage, /Do not copy the ZIP file itself/i);
  assert.match(installPage, /firmware-x3-x4\.bin/i);
  assert.match(installPage, /\.crosspoint/i);
  assert.match(installPage, /SD-card root/i);
  assert.match(installPage, /pokemon\*\.bin/i);
});

test('full install explicitly protects existing SD-card data', () => {
  assert.match(installPage, /merge/i);
  assert.match(installPage, /do not format/i);
  assert.match(installPage, /delete existing folders/i);
  assert.match(installPage, /books/i);
  assert.match(installPage, /sleep covers/i);
  assert.match(installPage, /reading progress/i);
});

test('page states X3 and X4 compatibility, inline tabs, and v0.1 link', () => {
  assert.match(installPage, /physically tested on X3 so far/i);
  assert.match(installPage, /inky\.crossink\.dev/i);
  assert.match(installPage, /xteink\.dve\.al/i);
  assert.match(installPage, /Firmware-only Wi-Fi update/i);
  assert.match(installPage, /data-tab="x3"/i);
  assert.match(installPage, /data-tab="x4"/i);
  assert.match(installPage, /data-tab="wifi"/i);
  assert.match(installPage, /release=v0\.2\.0/i);
  assert.match(installPage, /release=v0\.1\.2/i);
});

test('public installer uses release language', () => {
  assert.match(installPage, /Latest release/i);
  assert.doesNotMatch(installPage, /beta/i);
});
