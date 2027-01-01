const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const vm = require('node:vm');

const root = path.join(__dirname, '..');
const repoRoot = path.join(root, '..');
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
  const source = fs.readFileSync(path.join(repoRoot, 'Source', 'ModuleOrder.h'), 'utf8');
  const names = source.match(/moduleNames\s*\{([\s\S]*?)\};/)[1];
  const appNames = [...names.matchAll(/"([^"]+)"/g)].map(match => match[1]);
  assert.deepEqual(Object.values(modules).map(module => module.title).sort(), appNames.sort());
});

test('optional module tags match the 6-module default chain and 9 optional + menu processors', () => {
  const defaultKeys = ['gate', 'denoise', 'eq', 'compressor', 'de-esser', 'limiter'];
  const optionalKeys = ['plosive', 'de-click', 'dynamic-eq', 'gain-rider', 'clarity', 'room-echo', 'pitch', 'voice-fx', 'reverb'];
  const moduleSource = js.slice(0, js.indexOf('const tabs ='));
  const modules = vm.runInNewContext(`${moduleSource}\nmodules`);

  for (const key of defaultKeys) {
    assert.ok(!modules[key].optional, `${key} should not be optional in app.js`);
    const tabMatch = html.match(new RegExp(`<button[^>]*id="tab-${key}"[^>]*>([\\s\\S]*?)</button>`));
    assert.ok(tabMatch, `Missing tab-${key}`);
    assert.doesNotMatch(tabMatch[1], /<small>Optional<\/small>/i, `${key} tab should not show Optional`);
  }
  for (const key of optionalKeys) {
    assert.equal(modules[key].optional, true, `${key} should be optional in app.js`);
    const tabMatch = html.match(new RegExp(`<button[^>]*id="tab-${key}"[^>]*>([\\s\\S]*?)</button>`));
    assert.ok(tabMatch, `Missing tab-${key}`);
    assert.match(tabMatch[1], /<small>Optional<\/small>/, `${key} tab should show Optional`);
  }
});

test('hero dual downloads, spec strip, and setup section emphasize few-click simplicity', () => {
  const hero = html.slice(html.indexOf('id="top"'), html.indexOf('class="capabilities"'));
  assert.match(hero, /id="product-version" data-product-version>VOICE CONSOLE<\/span>/);
  assert.doesNotMatch(hero, /VOICE CONSOLE[^<]*V1\.2/);
  assert.equal((html.match(/data-product-version/g) || []).length, 3);
  assert.match(js, /querySelectorAll\('\[data-product-version\]'\)/);
  assert.match(hero, /in a few clicks/i);
  assert.match(hero, /data-release="installer"/);
  assert.match(hero, /data-release="vst3"/);

  const specStrip = html.slice(html.indexOf('class="capabilities"'), html.indexOf('id="how-it-works"'));
  assert.equal((specStrip.match(/class="spec-pill"/g) || []).length, 5);

  const setupIndex = html.indexOf('id="how-it-works"');
  const featuresIndex = html.indexOf('id="features"');
  assert.ok(setupIndex > 0 && setupIndex < featuresIndex);
  const setup = html.slice(setupIndex, featuresIndex);
  assert.match(setup, /Run one Windows installer/);
  assert.match(setup, /configures the virtual microphone route automatically/);
  assert.match(setup, /keeps.*speakers|keeping your Windows speakers/i);
  assert.match(setup, /Click Calibrate/);
});

test('interactive audition card has real MP3 assets and controls', () => {
  for (const file of ['audition-before.mp3', 'audition-after.mp3']) {
    const full = path.join(root, 'assets', file);
    assert.ok(fs.existsSync(full), `Missing ${file}`);
    assert.ok(fs.statSync(full).size > 10000, `${file} looks unexpectedly small`);
  }
  const card = html.slice(html.indexOf('id="audition-card"'), html.indexOf('class="steps"'));
  assert.match(card, /id="audition-before-btn"[^>]*>Before</);
  assert.match(card, /id="audition-after-btn"[^>]*>After</);
  assert.match(card, /id="audition-level-match"/);
  assert.match(card, /id="audition-waveform"/);
  assert.match(card, /assets\/audition-before\.mp3/);
  assert.match(card, /assets\/audition-after\.mp3/);
});

test('bento grid highlights core workflow without misleading latency claims', () => {
  const bento = html.slice(html.indexOf('class="bento-grid"'), html.indexOf('id="features"'));
  assert.equal((bento.match(/<article class="bento-card">/g) || []).length, 4);
  assert.match(bento, /3-Take Guided Calibration/);
  assert.match(bento, /Horizontal Chain &amp; \[\+\] Insertion/);
  assert.match(bento, /Virtual Auto-Routing/);
  assert.match(bento, /Quick-Switch Presets/);
  assert.doesNotMatch(html, /zero[- ]latency/i);
});

test('news and video spotlight present customer-facing highlights without dev-log notes', () => {
  assert.match(html, /href="#updates"/);
  const updatesIndex = html.indexOf('id="updates"');
  const downloadIndex = html.indexOf('id="download"');
  const footerIndex = html.indexOf('<footer');
  assert.ok(downloadIndex < updatesIndex && updatesIndex < footerIndex);
  const updates = html.slice(updatesIndex, footerIndex);
  assert.match(updates, /aria-labelledby="updates-title"/);
  assert.match(updates, /id="video"/);
  assert.match(updates, /id="release-spotlight-badge"/);
  assert.equal((updates.match(/<article class="news-card">/g) || []).length, 3);
  assert.match(updates, /virtual mic setup/i);
  assert.match(updates, /Ctrl<\/kbd>\+<kbd>Alt/);
  assert.match(updates, /Before &amp; After/i);
  assert.match(updates, /horizontal signal chain/i);
  assert.match(updates, /Limiter pinned at the end/i);
  for (const phrase of ['Product notes, with the details', 'TURDPOLISH JOURNAL', 'UI AUDIT', 'UI test run', 'Next checks']) {
    assert.ok(!html.includes(phrase), `Unexpected dev-log copy: ${phrase}`);
  }
});

test('presets and quick switch describe saved configurations', () => {
  assert.match(html, /href="#presets-and-effects"/);
  assert.match(html, /id="presets-and-effects"/);
  const chain = html.slice(html.indexOf('id="features"'), html.indexOf('id="presets-and-effects"'));
  const presets = html.slice(html.indexOf('id="presets-and-effects"'), html.indexOf('id="download"'));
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

test('product captures have the expected 2x dimensions', () => {
  const heights = { standalone: 1400, presets: 2080, gate: 1120, denoise: 1120, plosive: 1120, 'de-click': 1120,
    eq: 1120, 'dynamic-eq': 1120, compressor: 1120, 'de-esser': 1120, 'gain-rider': 1120, clarity: 1120,
    'room-echo': 1120, pitch: 508, 'voice-fx': 460, reverb: 460, limiter: 1120 };
  for (const [name, height] of Object.entries(heights)) {
    const png = fs.readFileSync(path.join(root, 'assets', `${name}.png`));
    assert.equal(png.subarray(0, 8).toString('hex'), '89504e470d0a1a0a', name);
    assert.equal(png.readUInt32BE(16), ['pitch', 'voice-fx', 'reverb'].includes(name) ? 1000 : 1760, name);
    assert.equal(png.readUInt32BE(20), height, name);
  }
});

test('footer preserves AfterHoursAudio branding with key links', () => {
  const footer = html.slice(html.indexOf('<footer'));
  assert.match(footer, /AfterHoursAudio/);
  assert.match(footer, /ko-fi\.com\/softx/);
  assert.match(footer, /youtu\.be\/PTLiZMXd7Ug/);
  assert.match(footer, /docs\/USER_GUIDE\.md/);
  assert.match(footer, /github\.com\/alexander-shch\/TurdPolish/);
});

test('docs screenshots are valid PNGs and markdown guides match horizontal chain', () => {
  const shots = ['standalone', 'analyze-and-compare', 'gate', 'denoise', 'eq', 'compressor', 'de-esser', 'reverb', 'limiter', 'global'];
  for (const name of shots) {
    const png = fs.readFileSync(path.join(repoRoot, 'docs', 'screenshots', `${name}.png`));
    assert.equal(png.subarray(0, 8).toString('hex'), '89504e470d0a1a0a', `docs/screenshots/${name}.png`);
    assert.ok(png.length > 5000, `docs/screenshots/${name}.png unexpectedly small`);
  }
  for (const docPath of [
    path.join(repoRoot, 'README.md'),
    path.join(repoRoot, 'docs', 'USER_GUIDE.md'),
    path.join(repoRoot, 'docs', 'INTERFACE_REFERENCE.md')
  ]) {
    const text = fs.readFileSync(docPath, 'utf8');
    assert.doesNotMatch(text, /Use the arrows to reorder processors within their group/i, docPath);
    assert.doesNotMatch(text, /Singing layer/i, docPath);
  }
});
