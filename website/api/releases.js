const latestUrl = 'https://api.github.com/repos/alexander-shch/TurdPolish/releases/latest';
const assetRoot = 'https://github.com/alexander-shch/TurdPolish/releases/download/';

function selectDownloads(release) {
  if (!release || release.draft || release.prerelease || !Array.isArray(release.assets)) return null;
  const downloads = {};
  for (const asset of release.assets) {
    if (!asset || typeof asset.name !== 'string' || typeof asset.browser_download_url !== 'string') continue;
    const match = /^TurdPolish-\d+\.\d+\.\d+(?:-[0-9A-Za-z.-]+)?-Windows-x64-(Setup\.exe|VST3\.zip)$/.exec(asset.name);
    if (!match || !asset.browser_download_url.startsWith(assetRoot)) continue;
    try {
      const url = new URL(asset.browser_download_url);
      const parts = url.pathname.split('/');
      if (url.search || url.hash || parts.length !== 7 || decodeURIComponent(parts.at(-1)) !== asset.name) continue;
      downloads[match[1] === 'Setup.exe' ? 'installer' : 'vst3'] = url.href;
    } catch { /* Ignore malformed asset URLs. */ }
  }
  return Object.keys(downloads).length ? downloads : null;
}

function selectVersion(release) {
  if (!release || typeof release.tag_name !== 'string') return null;
  const match = /^v((?:0|[1-9]\d*)\.(?:0|[1-9]\d*)\.(?:0|[1-9]\d*))$/.exec(release.tag_name);
  return match ? match[1] : null;
}

module.exports = async function handler(req, res) {
  if (req.method !== 'GET' && req.method !== 'HEAD') {
    res.setHeader('Allow', 'GET, HEAD');
    return res.status(405).json({ error: 'Method not allowed' });
  }
  try {
    const response = await fetch(latestUrl, {
      headers: { Accept: 'application/vnd.github+json', 'User-Agent': 'TurdPolish-Website' },
      signal: AbortSignal.timeout(8000)
    });
    if (!response.ok) throw new Error('Release unavailable');
    const release = await response.json();
    const downloads = selectDownloads(release);
    const version = selectVersion(release);
    if (!downloads || !version) throw new Error('No matching release information');
    res.setHeader('Cache-Control', 'no-store');
    res.setHeader('Vercel-CDN-Cache-Control', 'public, s-maxage=300, stale-while-revalidate=600');
    return res.status(200).json({ ...downloads, version });
  } catch {
    res.setHeader('Cache-Control', 'no-store');
    return res.status(503).json({ error: 'Release information unavailable' });
  }
};

module.exports.selectDownloads = selectDownloads;
module.exports.selectVersion = selectVersion;
