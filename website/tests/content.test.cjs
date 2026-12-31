const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const root = path.join(__dirname, '..');
const html = fs.readFileSync(path.join(root, 'index.html'), 'utf8');
const js = fs.readFileSync(path.join(root, 'app.js'), 'utf8');

test('all local image references and module tabs have matching assets', () => {
  for (const [, file] of html.matchAll(/(?:src|href)="(assets\/[^"#]+)"/g)) {
    assert.ok(fs.existsSync(path.join(root, file)), file);
  }
  const moduleSource = js.slice(0, js.indexOf('const tabs ='));
  const modules = vm.runInNewContext(`${moduleSource}\nmodules`);
  const keys = [...html.matchAll(/data-module="([^"]+)"/g)].map(match => match[1]);
  assert.deepEqual([...keys].sort(), Object.keys(modules).sort());
  for (const key of keys) {
    assert.ok(fs.existsSync(path.join(root, 'assets', `${key}.png`)), key);
    assert.ok(modules[key].title && modules[key].description, key);
  }
  const source = fs.readFileSync(path.join(root, '..', 'Source', 'ModuleOrder.h'), 'utf8');
  const names = source.match(/moduleNames\s*\{([\s\S]*?)\};/)[1];
  const appNames = [...names.matchAll(/"([^"]+)"/g)].map(match => match[1]);
  assert.deepEqual(Object.values(modules).map(module => module.title).sort(), appNames.sort());
});

test('product updates are detailed blog posts at the end of the page', () => {
  assert.match(html, /href="#updates"/);
  const updatesIndex = html.indexOf('id="updates"');
  const downloadIndex = html.indexOf('id="download"');
  const footerIndex = html.indexOf('<footer');
  assert.ok(downloadIndex < updatesIndex && updatesIndex < footerIndex);
  const updates = html.slice(updatesIndex, footerIndex);
  assert.match(updates, /aria-labelledby="updates-title"/);
  assert.match(updates, /TURDPOLISH JOURNAL/);
  assert.equal((updates.match(/<article class="update-post/g) || []).length, 4);
  assert.match(updates, /Session audition includes playback, looping, Before\/After comparison, and WAV load\/save controls/i);
  assert.match(updates, /Cleanup, Tone &amp; Dynamics, Creative, and Safety/);
  assert.match(updates, /numbered quick-switch slots/);
  assert.match(updates, /Ctrl<\/kbd>\+<kbd>Alt/);
  assert.match(updates, /Sound controls disclosure and processor-chain keyboard\/scroll access/);
});

test('presets and quick switch describe saved configurations', () => {
  assert.match(html, /href="#presets-and-effects"/);
  assert.match(html, /id="presets-and-effects"/);
  const chain = html.slice(html.indexOf('id="features"'), html.indexOf('id="presets-and-effects"'));
  const presets = html.slice(html.indexOf('id="presets-and-effects"'), html.indexOf('id="how-it-works"'));
  for (const key of ['pitch', 'voice-fx', 'reverb']) {
    assert.match(chain, new RegExp(`aria-controls="chain-panel"[^>]*data-module="${key}"`));
  }
  assert.doesNotMatch(html, /id="effect-panel"|aria-controls="effect-panel"/);
  assert.match(chain, /data-module="limiter"/);
  assert.match(chain, /Creative/);
  assert.match(chain, /Safety/);
  assert.match(presets, /factory and user presets share one pool/i);
  assert.match(presets, /learned noise and Reference Match profiles remain local/i);
  assert.match(presets, /numbered quick-switch slots/i);
  assert.match(presets, /Ctrl\+Alt\+F11/);
  assert.match(presets, /switch back without rebuilding the processing chain/i);
  assert.doesNotMatch(html, /Singing mode|Singing layer|Superstar/);
});

test('every processor tab opens its own capture and supports keyboard navigation', () => {
  const tabs = [...html.matchAll(/id="(tab-[^"]+)" aria-controls="([^"]+)"[^>]*data-module="([^"]+)"/g)].map(([, id, controls, key]) => ({
    id, dataset: { module: key }, attrs: { 'aria-controls': controls }, events: {},
    getAttribute(name) { return this.attrs[name]; },
    setAttribute(name, value) { this.attrs[name] = value; },
    addEventListener(name, fn) { this.events[name] = fn; },
    focus() { this.focused = true; }
  }));
  const elements = Object.fromEntries(['#chain-panel', '#mobile-module', '#module-number', '#module-title', '#module-description',
    '#module-context', '#module-image', '#effect-panel', '#effect-title', '#effect-description', '#effect-image']
    .map(key => [key, { setAttribute(name, value) { this[name] = value; } }]));
  const document = { querySelectorAll: () => tabs, querySelector: key => elements[key] };
  vm.runInNewContext(`const mobile = { matches: false };\n${js.slice(0, js.indexOf('const mobile ='))}`, { document });
  for (const tab of tabs) {
    const controls = tab.getAttribute('aria-controls');
    const group = tabs.filter(item => item.getAttribute('aria-controls') === controls);
    const otherSelection = tabs.filter(item => !group.includes(item)).map(item => item.attrs['aria-selected']);
    tab.events.click();
    const effect = controls === 'effect-panel';
    assert.equal(elements[effect ? '#effect-image' : '#module-image'].src, `assets/${tab.dataset.module}.png`);
    assert.equal(elements[`#${controls}`]['aria-labelledby'], tab.id);
    assert.equal(group.filter(item => item.attrs['aria-selected'] === 'true').length, 1);
    assert.deepEqual(tabs.filter(item => !group.includes(item)).map(item => item.attrs['aria-selected']), otherSelection);
  }
  let prevented = false;
  tabs.at(-1).events.keydown({ key: 'Home', preventDefault() { prevented = true; } });
  assert.ok(prevented && tabs[0].focused);
  tabs[0].events.keydown({ key: 'ArrowLeft', preventDefault() {} });
  assert.ok(tabs.at(-1).focused);
  tabs[0].events.keydown({ key: 'ArrowUp', preventDefault() {} });
  assert.ok(tabs.at(-1).focused);
});

test('mobile processor picker covers the processing chain in groups', () => {
  const picker = html.match(/<select id="mobile-module"[^>]*>([\s\S]*?)<\/select>/)[1];
  const options = [...picker.matchAll(/<option value="([^"]+)"/g)].map(([, key]) => key);
  const chain = [...html.matchAll(/aria-controls="chain-panel"[^>]*data-module="([^"]+)"/g)].map(([, key]) => key);
  assert.deepEqual(options.sort(), chain.sort());
  assert.equal((picker.match(/<optgroup /g) || []).length, 4);
});

test('product captures have the expected dimensions', () => {
  const heights = { standalone: 700, presets: 1040, gate: 560, denoise: 560, plosive: 560, 'de-click': 560,
    eq: 560, 'dynamic-eq': 560, compressor: 560, 'de-esser': 560, 'gain-rider': 560, clarity: 560,
    'room-echo': 560, pitch: 254, 'voice-fx': 230, reverb: 230, limiter: 560 };
  for (const [name, height] of Object.entries(heights)) {
    const png = fs.readFileSync(path.join(root, 'assets', `${name}.png`));
    assert.equal(png.subarray(0, 8).toString('hex'), '89504e470d0a1a0a', name);
    assert.equal(png.readUInt32BE(16), ['pitch', 'voice-fx', 'reverb'].includes(name) ? 500 : 880, name);
    assert.equal(png.readUInt32BE(20), height, name);
  }
});
