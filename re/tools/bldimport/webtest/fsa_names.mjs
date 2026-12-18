// fsa_names.mjs - issue #4 (2026-12-18): the page's game-folder writer (bldweb.js handleFS) against Chrome's name rule
// (nodefs.mjs chromiumRefuses: a .ini name throws "Name is not allowed." on Windows), in a temp folder, no game files.
//
//   node re/tools/bldimport/webtest/fsa_names.mjs
//
// Checks: the importer's own output names pass the rule; a refused name makes writeNew throw a BldError that names the
// file and leaves no <name>.bldimport-tmp behind; a .ini an older install wrote (Python tool, .zip route) is found,
// read and removed (through the handle's own remove(), which needs no name); a normal write lands.
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';
import { createRequire } from 'node:module';
import { fileURLToPath } from 'node:url';
import { DirHandle, chromiumRefuses } from './nodefs.mjs';

const here = path.dirname(fileURLToPath(import.meta.url));
const src = fs.readFileSync(path.join(here, '..', 'bldweb.js'), 'utf8');
const B = createRequire(import.meta.url)(path.join(here, '..', 'bldweb.js'));
const tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'fsa-names-'));
const total = 8;
let k = 0, bad = 0;
const line = (what, ok, extra = '') => { k++; bad += !ok; console.log(`[${k}/${total}] ${what} ${ok ? 'PASS' : 'FAIL'}${extra ? ' ' + extra : ''}`); };
try {
  // 1 every plugin file name the importer writes (string constants ending in a file name under Apps/PlugIn)
  const outs = [...src.matchAll(/'(bldimport[a-z_]*\.[A-Za-z]+)'/g)].map(m => m[1]);
  const refused = outs.filter(chromiumRefuses);
  line(`importer plugin file names pass Chrome's rule (${[...new Set(outs)].join(', ')})`, outs.length >= 4 && !refused.length, refused.join(', '));
  const fsys = B.handleFS(new DirHandle(tmp));
  const data = new TextEncoder().encode('[Variants]\r\n');
  // 2-3 a refused name: a clear BldError naming the file, and no temp file left behind
  let err = null;
  try { await fsys.writeNew('Apps/PlugIn/bldimport/refused_by_chrome.ini', data); } catch (e) { err = e; }
  line('writeNew of a .ini name throws a BldError naming the file', !!err && err instanceof B.BldError &&
    /could not write Apps\/PlugIn\/bldimport\/refused_by_chrome\.ini/.test(err.message) && /refuses to create/.test(err.message), err ? err.message : 'no error');
  const left = fs.readdirSync(path.join(tmp, 'Apps', 'PlugIn', 'bldimport'));
  line('no .bldimport-tmp left after the refusal', !left.some(n => n.endsWith('.bldimport-tmp')), left.join(', '));
  // 4 the new name lands
  await fsys.writeNew('Apps/PlugIn/bldimport/bldimport_civic.txt', data);
  line('writeNew bldimport_civic.txt lands, no temp file', fs.existsSync(path.join(tmp, 'Apps', 'PlugIn', 'bldimport', 'bldimport_civic.txt')) &&
    !fs.readdirSync(path.join(tmp, 'Apps', 'PlugIn', 'bldimport')).some(n => n.endsWith('.bldimport-tmp')));
  // 5-7 a .ini an older install left: exists() and read() find it by listing, remove() takes it away by handle
  const old = path.join(tmp, 'Apps', 'PlugIn', 'bldimport', 'bldimport_landmarks.ini');
  fs.writeFileSync(old, '[0xB1D10002,0x00009472]\r\nlock=pop 1000\r\n');
  line('an old .ini is found (exists) although Chrome will not open it by name', await fsys.exists('Apps/PlugIn/bldimport/bldimport_landmarks.ini'));
  const got = new TextDecoder().decode(await fsys.read('Apps/PlugIn/bldimport/bldimport_landmarks.ini'));
  line('an old .ini is read through its listed handle', got.startsWith('[0xB1D10002'));
  await fsys.remove('Apps/PlugIn/bldimport/bldimport_landmarks.ini');
  line('an old .ini is removed through the handle (no name check)', !fs.existsSync(old));
  // 8 the rule itself refuses what Chrome refuses
  const want = { 'bldimport_civic.ini': true, 'x.cfg': true, 'desktop.ini': true, 'x.lnk': true, 'CON': true, 'x.': true,
    'bldimport_civic.txt': false, 'bldimport.dat': false, 'bldimport.pin': false, 'state.json': false, 'B1D10001_bldimport.DAT': false };
  const wrong = Object.entries(want).filter(([n, v]) => chromiumRefuses(n) !== v).map(([n]) => n);
  line('the rule: .ini / .cfg / desktop.ini / .lnk / CON / trailing dot refused, .txt / .dat / .pin / .json allowed', !wrong.length, wrong.join(', '));
} finally {
  fs.rmSync(tmp, { recursive: true, force: true });
}
console.log(`${total - bad} of ${total} passed`);
process.exit(bad ? 1 : 0);
