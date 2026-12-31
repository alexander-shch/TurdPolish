const modules = {
  gate: { number: '01', title: 'Gate', description: 'Control sound between phrases with threshold, hold, release and lookahead settings.' },
  denoise: { number: '02', title: 'Denoise', description: 'Reduce steady background noise automatically. A calibration profile can improve consistency.' },
  plosive: { number: '03', title: 'Plosive Filter', description: 'Reduce low-frequency bursts from P and B sounds. Adjust the amount to protect low notes.', optional: true },
  'de-click': { number: '04', title: 'De-Click', description: 'Suppress isolated sample spikes with adjustable sensitivity.', optional: true },
  eq: { number: '05', title: 'EQ', description: 'Shape the frequency balance with editable filter points and clearly labeled frequency zones.' },
  'dynamic-eq': { number: '06', title: 'Dynamic EQ', description: 'Reduce a frequency range when its level crosses the threshold.', optional: true },
  compressor: { number: '07', title: 'Compressor', description: 'Manage dynamic range and compare the input, compressed signal and final output.' },
  'de-esser': { number: '08', title: 'De-Esser', description: 'Tame harsh sibilance with adjustable frequency, threshold and maximum reduction.' },
  'gain-rider': { number: '09', title: 'Gain Rider', description: 'Adjust speech level toward a target while limiting gain and avoiding quiet background noise.', optional: true },
  clarity: { number: '10', title: 'Clarity', description: 'Add a gentle presence boost for speech intelligibility.', optional: true },
  'room-echo': { number: '11', title: 'Room Echo Reduction', description: 'Attenuate decaying room tails with a light, adjustable reduction.', optional: true },
  pitch: { number: '12', title: 'Pitch Correction', description: 'Correct monophonic singing toward a selected key and scale. Adjust the correction strength.', optional: true, effect: true, captureHeight: 254 },
  'voice-fx': { number: '13', title: 'Voice FX', description: 'Blend Radio, Telephone, Robot or Cinematic character effects with the original voice.', optional: true, effect: true, captureHeight: 230 },
  reverb: { number: '14', title: 'Reverb', description: 'Add a short room sound with adjustable size and dry/wet mix.', optional: true, effect: true, captureHeight: 230 },
  limiter: { number: '15', title: 'Limiter', description: 'Set an output ceiling to keep peaks under control at the end of the chain.' }
};

const tabs = [...document.querySelectorAll('[data-module]')];
function selectModule(tab, group, focus = false) {
  const key = tab.dataset.module;
  const module = modules[key];
  for (const item of group) {
    const active = item === tab;
    item.setAttribute('aria-selected', String(active));
    item.tabIndex = active ? 0 : -1;
  }
  document.querySelector('#chain-panel').setAttribute('aria-labelledby', mobile.matches ? 'mobile-module-label' : tab.id);
  document.querySelector('#mobile-module').value = key;
  document.querySelector('#module-number').textContent = module.number;
  document.querySelector('#module-context').textContent = module.optional
    ? 'Optional processor (+ menu). Add it anywhere ahead of the Limiter or load a preset that uses it.'
    : 'Included in the default 6-module processing chain.';
  document.querySelector('#module-title').textContent = module.title;
  document.querySelector('#module-description').textContent = module.description;
  const image = document.querySelector('#module-image');
  image.src = `assets/${key}.png`;
  image.alt = `TurdPolish ${module.title} controls`;
  image.width = module.effect ? 500 : 880;
  image.height = module.effect ? module.captureHeight : 560;
  if (focus) tab.focus();
}
for (const tab of tabs) {
  const group = tabs.filter(item => item.getAttribute('aria-controls') === tab.getAttribute('aria-controls'));
  tab.addEventListener('click', () => selectModule(tab, group));
  tab.addEventListener('keydown', event => {
    const index = group.indexOf(tab);
    const directions = { ArrowRight: 1, ArrowDown: 1, ArrowLeft: -1, ArrowUp: -1 };
    let next;
    if (event.key in directions) next = (index + directions[event.key] + group.length) % group.length;
    else if (event.key === 'Home') next = 0;
    else if (event.key === 'End') next = group.length - 1;
    else return;
    event.preventDefault();
    selectModule(group[next], group, true);
  });
}

const mobile = window.matchMedia('(max-width: 700px)');
const tabList = document.querySelector('.chain-tabs');
function updateOrientation() {
  tabList.setAttribute('aria-orientation', 'horizontal');
  document.querySelector('#chain-panel').setAttribute('role', mobile.matches ? 'region' : 'tabpanel');
  const selected = tabs.find(tab => tab.getAttribute('aria-controls') === 'chain-panel' && tab.getAttribute('aria-selected') === 'true');
  if (selected) document.querySelector('#chain-panel').setAttribute('aria-labelledby', mobile.matches ? 'mobile-module-label' : selected.id);
}
document.querySelector('#mobile-module').addEventListener('change', event => {
  const tab = tabs.find(item => item.dataset.module === event.target.value && item.getAttribute('aria-controls') === 'chain-panel');
  if (tab) selectModule(tab, tabs.filter(item => item.getAttribute('aria-controls') === 'chain-panel'));
});
mobile.addEventListener('change', updateOrientation);
updateOrientation();

const menuButton = document.querySelector('.menu-toggle');
const navigation = document.querySelector('#navigation');
function closeMenu() {
  navigation.classList.remove('open');
  menuButton.setAttribute('aria-expanded', 'false');
  menuButton.setAttribute('aria-label', 'Open navigation');
}
menuButton.addEventListener('click', () => {
  if (navigation.classList.contains('open')) closeMenu();
  else {
    navigation.classList.add('open');
    menuButton.setAttribute('aria-expanded', 'true');
    menuButton.setAttribute('aria-label', 'Close navigation');
  }
});
navigation.addEventListener('click', event => { if (event.target.closest('a')) closeMenu(); });
document.addEventListener('keydown', event => {
  if (event.key === 'Escape' && navigation.classList.contains('open')) { closeMenu(); menuButton.focus(); }
});
mobile.addEventListener('change', closeMenu);

async function showProjectMetrics() {
  try {
    const response = await fetch('/api/metrics');
    if (!response.ok) return;
    const data = await response.json();
    if (Number.isSafeInteger(data.downloads) && data.downloads >= 0) {
      const count = new Intl.NumberFormat().format(data.downloads);
      for (const label of document.querySelectorAll('.download-count')) {
        label.textContent = `Join the community · ${count} ${data.downloads === 1 ? 'download' : 'downloads'}`;
        label.hidden = false;
      }
      const spotlightDownloads = document.querySelector('#release-spotlight-downloads');
      if (spotlightDownloads) {
        spotlightDownloads.textContent = `${count} ${data.downloads === 1 ? 'download' : 'downloads'}`;
        spotlightDownloads.hidden = false;
      }
    }
    if (Number.isSafeInteger(data.visitors) && data.visitors >= 0) {
      const count = new Intl.NumberFormat().format(data.visitors);
      document.querySelector('#hero-visitors-value').textContent = `${count} ${data.visitors === 1 ? 'visitor' : 'visitors'} · last 30 days`;
      document.querySelector('.hero-visitors').hidden = false;
    }
  } catch {
    // Keep unavailable metrics hidden rather than displaying a fabricated count.
  }
}
showProjectMetrics();

async function setReleaseLinks() {
  try {
    const response = await fetch('/api/releases');
    if (!response.ok) return;
    const downloads = await response.json();
    if (typeof downloads.version === 'string' && /^\d+\.\d+\.\d+$/.test(downloads.version)) {
      for (const label of document.querySelectorAll('[data-product-version]'))
        label.textContent = `VOICE CONSOLE · V${downloads.version}`;
      const spotlightBadge = document.querySelector('#release-spotlight-badge');
      if (spotlightBadge) spotlightBadge.textContent = `RELEASE V${downloads.version}`;
    }
    const keys = ['installer', 'vst3'];
    for (const key of keys) {
      if (typeof downloads[key] !== 'string') continue;
      for (const link of document.querySelectorAll(`[data-release="${key}"]`)) link.href = downloads[key];
    }
    if (keys.every(key => typeof downloads[key] === 'string'))
      document.querySelector('#download-hint').textContent = 'Direct downloads from the latest GitHub release.';
  } catch {
    // Keep the release-page links available when release information is offline.
  }
}
setReleaseLinks();

// Interactive Before / After voice audition player powered by real 48 kHz engine exports.
const auditionCard = document.querySelector('#audition-card');
if (auditionCard) {
  const waveBefore = [0.416, 0.497, 0.439, 0.262, 0.183, 0.28, 0.298, 0.272, 0.167, 0.224, 0.255, 0.178, 0.127, 0.073, 0.165, 0.218, 0.523, 0.386, 0.302, 0.244, 0.111, 0.422, 0.309, 0.306, 0.218, 0.257, 0.206, 0.513, 0.647, 0.231, 0.229, 0.072, 0.064, 0.068, 0.116, 0.226, 0.457, 0.507, 0.202, 0.515, 0.603, 0.444, 0.24, 0.635, 0.513, 0.217, 0.145, 0.087, 0.042, 0.046, 0.299, 0.493, 0.423, 0.368, 0.201, 0.04, 0.04, 0.04, 0.04, 0.04, 0.849, 0.812, 0.551, 0.146, 0.465, 0.449, 0.255, 0.067, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.163, 0.307, 0.405, 0.208];
  const waveAfter = [0.618, 0.666, 0.582, 0.37, 0.278, 0.431, 0.442, 0.408, 0.25, 0.349, 0.393, 0.304, 0.193, 0.097, 0.26, 0.353, 0.753, 0.519, 0.438, 0.38, 0.196, 0.652, 0.435, 0.456, 0.341, 0.375, 0.293, 0.719, 0.743, 0.298, 0.483, 0.099, 0.116, 0.127, 0.152, 0.383, 0.631, 0.68, 0.409, 0.7, 0.734, 0.529, 0.362, 0.795, 0.618, 0.303, 0.284, 0.177, 0.04, 0.04, 0.465, 0.674, 0.57, 0.51, 0.309, 0.04, 0.064, 0.043, 0.04, 0.04, 1.0, 0.842, 0.611, 0.271, 0.644, 0.606, 0.366, 0.113, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.04, 0.259, 0.514, 0.621, 0.305];
  const MATCH_GAIN = 0.6839; // 10^((-25.3 - (-22.0)) / 20)
  const CLIP_DURATION = 10;

  const beforeBtn = document.querySelector('#audition-before-btn');
  const afterBtn = document.querySelector('#audition-after-btn');
  const matchBtn = document.querySelector('#audition-level-match');
  const playBtn = document.querySelector('#audition-play');
  const timeLabel = document.querySelector('#audition-time');
  const outputStat = document.querySelector('#audition-output-stat');
  const statusEl = document.querySelector('#audition-status');
  const waveformEl = document.querySelector('#audition-waveform');
  const playheadEl = document.querySelector('#audition-playhead');
  const beforeRow = document.querySelector('.wave-row-before');
  const afterRow = document.querySelector('.wave-row-after');
  const audioBefore = document.querySelector('#audio-before');
  const audioAfter = document.querySelector('#audio-after');

  const renderBars = (container, values) => {
    const frag = document.createDocumentFragment();
    const bars = [];
    for (const v of values) {
      const bar = document.createElement('span');
      bar.style.height = `${Math.round(v * 100)}%`;
      frag.appendChild(bar);
      bars.push(bar);
    }
    container.appendChild(frag);
    return bars;
  };
  const beforeBars = renderBars(document.querySelector('#wave-bars-before'), waveBefore);
  const afterBars = renderBars(document.querySelector('#wave-bars-after'), waveAfter);

  let activeMode = 'after';
  let levelMatch = true;
  let playing = false;
  let rafId = 0;

  const getDuration = () => {
    const d = audioAfter.duration || audioBefore.duration;
    return Number.isFinite(d) && d > 0 ? d : CLIP_DURATION;
  };

  const getActiveAudio = () => (activeMode === 'after' ? audioAfter : audioBefore);
  const getInactiveAudio = () => (activeMode === 'after' ? audioBefore : audioAfter);

  const formatTime = seconds => {
    const s = Math.max(0, Math.floor(seconds));
    return `0:${String(s).padStart(2, '0')}`;
  };

  const applyMix = () => {
    const isBefore = activeMode === 'before';
    audioBefore.muted = !isBefore;
    audioBefore.volume = 1;
    audioAfter.muted = isBefore;
    audioAfter.volume = levelMatch ? MATCH_GAIN : 1;

    beforeBtn.setAttribute('aria-pressed', String(isBefore));
    afterBtn.setAttribute('aria-pressed', String(!isBefore));
    matchBtn.setAttribute('aria-pressed', String(levelMatch));
    beforeRow.classList.toggle('is-active', isBefore);
    afterRow.classList.toggle('is-active', !isBefore);

    if (outputStat) {
      outputStat.textContent = levelMatch
        ? '-25.3 dBFS (Level matched)'
        : '-22.0 dBFS · -1.0 dBFS ceiling';
    }
  };

  const updateProgressUI = time => {
    const duration = getDuration();
    const clamped = Math.max(0, Math.min(duration, time));
    const ratio = duration > 0 ? clamped / duration : 0;
    const pct = ratio * 100;
    playheadEl.style.left = `${pct}%`;
    waveformEl.setAttribute('aria-valuemax', String(Math.round(duration)));
    waveformEl.setAttribute('aria-valuenow', String(Math.round(clamped * 10) / 10));
    timeLabel.textContent = `${formatTime(clamped)} / ${formatTime(duration)}`;

    const playedCount = Math.floor(ratio * beforeBars.length);
    for (let i = 0; i < beforeBars.length; i++) {
      const played = i < playedCount;
      beforeBars[i].classList.toggle('is-played', played);
      afterBars[i].classList.toggle('is-played', played);
    }
  };

  const setPlayingState = nextPlaying => {
    playing = nextPlaying;
    playBtn.classList.toggle('is-playing', playing);
    playBtn.setAttribute('aria-label', playing ? 'Pause voice preview' : 'Play voice preview');
    if (rafId) {
      cancelAnimationFrame(rafId);
      rafId = 0;
    }
    if (playing) {
      const tick = () => {
        if (!playing) return;
        updateProgressUI(getActiveAudio().currentTime);
        rafId = requestAnimationFrame(tick);
      };
      rafId = requestAnimationFrame(tick);
    }
  };

  const switchMode = mode => {
    if (activeMode === mode) return;
    const previous = getActiveAudio();
    const current = previous.currentTime;
    activeMode = mode;
    const next = getActiveAudio();
    if (Math.abs(next.currentTime - current) > 0.03) {
      try { next.currentTime = current; } catch { /* Audio not yet seekable. */ }
    }
    applyMix();
  };

  const seekTo = time => {
    const duration = getDuration();
    const clamped = Math.max(0, Math.min(duration, time));
    for (const el of [audioBefore, audioAfter]) {
      try { el.currentTime = clamped; } catch { /* Audio not yet seekable. */ }
    }
    updateProgressUI(clamped);
  };

  const stopBoth = resetToStart => {
    audioBefore.pause();
    audioAfter.pause();
    if (resetToStart) seekTo(0);
    setPlayingState(false);
  };

  playBtn.addEventListener('click', async () => {
    statusEl.hidden = true;
    if (playing) {
      stopBoth(false);
      return;
    }
    const duration = getDuration();
    if (getActiveAudio().currentTime >= duration - 0.05) seekTo(0);
    const current = getActiveAudio().currentTime;
    const other = getInactiveAudio();
    if (Math.abs(other.currentTime - current) > 0.03) {
      try { other.currentTime = current; } catch { /* Audio not yet seekable. */ }
    }
    applyMix();
    try {
      await Promise.all([audioBefore.play(), audioAfter.play()]);
      setPlayingState(true);
    } catch {
      stopBoth(false);
      statusEl.textContent = 'Audio preview could not be played in this browser. Try downloading the installer or opening the YouTube video below.';
      statusEl.hidden = false;
    }
  });

  beforeBtn.addEventListener('click', () => switchMode('before'));
  afterBtn.addEventListener('click', () => switchMode('after'));
  matchBtn.addEventListener('click', () => {
    levelMatch = !levelMatch;
    applyMix();
  });

  const onEnded = () => stopBoth(true);
  const onTimeUpdate = event => {
    if (event.target === getActiveAudio()) updateProgressUI(event.target.currentTime);
  };
  const onAudioError = () => {
    if (playing) stopBoth(false);
    statusEl.textContent = 'Audio preview is currently unavailable.';
    statusEl.hidden = false;
  };
  for (const el of [audioBefore, audioAfter]) {
    el.addEventListener('ended', onEnded);
    el.addEventListener('timeupdate', onTimeUpdate);
    el.addEventListener('error', onAudioError);
    el.addEventListener('loadedmetadata', () => updateProgressUI(getActiveAudio().currentTime));
  }

  let scrubbing = false;
  const scrubFromEvent = event => {
    const rect = waveformEl.getBoundingClientRect();
    if (rect.width <= 0) return;
    const ratio = Math.max(0, Math.min(1, (event.clientX - rect.left) / rect.width));
    seekTo(ratio * getDuration());
  };
  waveformEl.addEventListener('pointerdown', event => {
    scrubbing = true;
    waveformEl.setPointerCapture?.(event.pointerId);
    scrubFromEvent(event);
  });
  waveformEl.addEventListener('pointermove', event => {
    if (scrubbing) scrubFromEvent(event);
  });
  waveformEl.addEventListener('pointerup', () => { scrubbing = false; });
  waveformEl.addEventListener('pointercancel', () => { scrubbing = false; });
  waveformEl.addEventListener('keydown', event => {
    if (event.key === 'ArrowRight' || event.key === 'ArrowUp') {
      event.preventDefault();
      seekTo(getActiveAudio().currentTime + 1);
    } else if (event.key === 'ArrowLeft' || event.key === 'ArrowDown') {
      event.preventDefault();
      seekTo(getActiveAudio().currentTime - 1);
    } else if (event.key === 'Home') {
      event.preventDefault();
      seekTo(0);
    } else if (event.key === 'End') {
      event.preventDefault();
      seekTo(getDuration());
    }
  });

  applyMix();
  updateProgressUI(0);
}
