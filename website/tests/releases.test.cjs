const test = require('node:test');
const assert = require('node:assert/strict');
const handler = require('../api/releases.js');

const root = 'https://github.com/alexander-shch/TurdPolish/releases/download/v0.17.0/';
const asset = suffix => {
  const name = `TurdPolish-0.17.0-Windows-x64-${suffix}`;
  return { name, browser_download_url: root + name };
};
function response() {
  return { headers: {}, setHeader(k, v) { this.headers[k] = v; }, status(code) { this.code = code; return this; },
    json(body) { this.body = body; return this; } };
}

test('selects only the Windows installer and VST3 archive from published releases', () => {
  const installer = asset('Setup.exe'), vst3 = asset('VST3.zip');
  assert.deepEqual(handler.selectDownloads({ assets: [installer, vst3, asset('other.exe')] }),
    { installer: installer.browser_download_url, vst3: vst3.browser_download_url });
  assert.equal(handler.selectDownloads({ draft: true, assets: [installer] }), null);
  assert.equal(handler.selectDownloads({ prerelease: true, assets: [installer] }), null);
  assert.equal(handler.selectDownloads({ assets: [{ ...installer, browser_download_url: 'https://example.com/file.exe' }] }), null);
  assert.equal(handler.selectDownloads({ assets: [{ ...installer, browser_download_url: root + 'wrong.exe' }] }), null);
  assert.equal(handler.selectDownloads({ assets: null }), null);
});

test('selects only a valid stable release version for display', () => {
  assert.equal(handler.selectVersion({ tag_name: 'v0.17.0' }), '0.17.0');
  for (const tag_name of ['v0.17', 'v0.17.0-rc.1', 'v00.17.0', 'latest', '0.17.0'])
    assert.equal(handler.selectVersion({ tag_name }), null, tag_name);
});

test('fetches metadata only and handles unavailable releases', async () => {
  const previous = global.fetch;
  try {
    global.fetch = async url => {
      assert.equal(url, 'https://api.github.com/repos/alexander-shch/TurdPolish/releases/latest');
      return { ok: true, json: async () => ({ tag_name: 'v0.17.0', assets: [asset('Setup.exe'), asset('VST3.zip')] }) };
    };
    const ok = response();
    await handler({ method: 'GET' }, ok);
    assert.equal(ok.code, 200);
    assert.ok(ok.body.installer && ok.body.vst3);
    assert.equal(ok.body.version, '0.17.0');
    global.fetch = async () => { throw new Error('offline'); };
    const offline = response();
    await handler({ method: 'GET' }, offline);
    assert.equal(offline.code, 503);
    const denied = response();
    await handler({ method: 'POST' }, denied);
    assert.equal(denied.code, 405);
  } finally { global.fetch = previous; }
});
