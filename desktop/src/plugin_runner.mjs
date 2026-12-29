// Euthopiar Desktop Plugin Runner (Node.js host for QuickJS-compatible Euthopiar plugins)
// Usage: node plugin_runner.mjs <plugin.js> <argsJson>
// Prints a single JSON object line: { "ok": true, "provider": "...", "streams": [...] }

import { readFileSync } from 'node:fs';
import { createRequire } from 'node:module';
import vm from 'node:vm';

// Guard against flaky sub-server promises inside community plugins crashing the runner
process.on('unhandledRejection', () => {});
process.on('uncaughtException', () => {});

const [, , pluginPath, rawArgs] = process.argv;

if (!pluginPath || !rawArgs) {
  process.stdout.write(JSON.stringify({ ok: false, error: 'Missing pluginPath or argsJson', streams: [] }) + '\n');
  process.exit(0);
}

let callArgs = {};
try {
  callArgs = JSON.parse(rawArgs);
} catch (e) {
  process.stdout.write(JSON.stringify({ ok: false, error: 'Invalid argsJson: ' + e.message, streams: [] }) + '\n');
  process.exit(0);
}

function parseQuality(text) {
  if (!text) return 'Auto';
  const t = String(text);
  if (/2160p\b/i.test(t)) return '4K 2160p';
  if (/1080[pi]\b|fhd\b/i.test(t)) return '1080p';
  if (/720p\b/i.test(t)) return '720p';
  if (/(?:480|576)p\b|sd\b/i.test(t)) return '480p';
  const clean = t
    .replace(/\bds-?4k\b/gi, '')
    .replace(/\b4k[-_ ]?hdhub[a-z0-9.]*\b/gi, '')
    .replace(/4k[- ]?remaster(?:ed)?/gi, '')
    .replace(/4k[- ]?sdr/gi, '')
    .replace(/4k[- ]?hdr/gi, '');
  if (/\b(?:4k|uhd)\b/i.test(clean)) return '4K 2160p';
  if (/\bhd\b/i.test(clean)) return '720p';
  return 'Auto';
}

function qualityScore(q) {
  const s = String(q || '').toLowerCase();
  if (s.includes('2160') || s.includes('4k') || s.includes('uhd')) return 400;
  if (s.includes('1440')) return 320;
  if (s.includes('1080') || s.includes('fhd')) return 300;
  if (s.includes('720')) return 200;
  if (s.includes('480') || s.includes('576')) return 100;
  if (s.includes('auto')) return 220;
  return 150;
}

function parseAudio(stream) {
  if (stream && stream.audio && stream.audio.badge) {
    return {
      isMulti: Boolean(stream.audio.isMulti),
      tag: String(stream.audio.tag || stream.language || 'ENG').toUpperCase(),
      badge: String(stream.audio.badge)
    };
  }
  const text = [stream?.name, stream?.title, stream?.rawTitle, stream?.description, stream?.language].filter(Boolean).join(' ').toUpperCase();
  const langs = [];
  const rules = [
    [/\b(HINDI|HIN)\b/, 'HIN'],
    [/\b(ENGLISH|ENG)\b/, 'ENG'],
    [/\b(TAMIL|TAM)\b/, 'TAM'],
    [/\b(TELUGU|TEL)\b/, 'TEL'],
    [/\b(MALAYALAM|MAL)\b/, 'MAL'],
    [/\b(KANNADA|KAN)\b/, 'KAN'],
    [/\b(JAPANESE|JPN|SUB|DUB)\b/, 'JPN'],
    [/\b(KOREAN|KOR)\b/, 'KOR'],
    [/\b(SPANISH|SPA)\b/, 'SPA'],
    [/\b(FRENCH|FRA)\b/, 'FRA'],
    [/\b(GERMAN|GER)\b/, 'GER']
  ];
  for (const [re, code] of rules) {
    if (re.test(text) && !langs.includes(code)) langs.push(code);
  }
  const isMulti = /\b(MULTI|DUAL|MULTI-AUDIO|DUAL-AUDIO)\b/.test(text) || langs.length > 1;
  if (isMulti) {
    return {
      isMulti: true,
      tag: 'MULTI',
      badge: langs.length > 0 ? '[MULTI] [' + langs.join(' · ') + ']' : '[MULTI]'
    };
  }
  if (langs.length === 1) {
    return { isMulti: false, tag: langs[0], badge: '[' + langs[0] + ']' };
  }
  return { isMulti: false, tag: 'ENG', badge: '[ENG]' };
}

function normalizeStream(raw, fallbackProvider) {
  if (!raw || typeof raw !== 'object') return null;
  const url = String(raw.url || raw.externalUrl || '').trim();
  if (!url || (!url.startsWith('http://') && !url.startsWith('https://'))) return null;
  // Filter obvious dead cyberlockers
  if (/fuckingfast\.net|rapidgator|1fichier|katfile/i.test(url)) return null;

  const combinedText = [raw.quality, raw.name, raw.title, raw.rawTitle, raw.description].filter(Boolean).join(' ');
  const quality = raw.quality && String(raw.quality).trim() ? parseQuality(raw.quality) : parseQuality(combinedText);
  const audio = parseAudio(raw);
  const headers = (raw.headers && typeof raw.headers === 'object') ? raw.headers : {};
  const subtitles = Array.isArray(raw.subtitles)
    ? raw.subtitles
        .filter((s) => s && typeof s.url === 'string' && s.url.startsWith('http'))
        .map((s) => ({ url: s.url, lang: String(s.lang || s.language || s.label || 'Subtitle') }))
    : [];

  const lowerUrl = url.split(/[?#]/)[0].toLowerCase();
  const isHls = lowerUrl.endsWith('.m3u8') || raw.type === 'm3u8' || /\/hls\/|master\.m3u8/i.test(url);
  const isDash = lowerUrl.endsWith('.mpd') || raw.type === 'mpd';
  const format = isHls ? 'HLS' : (isDash ? 'DASH' : (raw.format ? String(raw.format).toUpperCase() : (lowerUrl.endsWith('.mkv') ? 'MKV' : 'MP4')));

  const tags = Array.isArray(raw.tags) ? raw.tags.map(String) : [];
  if (raw.hdrType && !tags.includes(String(raw.hdrType))) tags.unshift(String(raw.hdrType));
  if (raw.sourceType && !tags.includes(String(raw.sourceType))) tags.unshift(String(raw.sourceType));
  if (raw.codec && !tags.includes(String(raw.codec))) tags.push(String(raw.codec));
  if (raw.audioFormat && !tags.includes(String(raw.audioFormat))) tags.push(String(raw.audioFormat));

  const provider = String(raw.provider || fallbackProvider || 'plugin');
  const server = String(raw.server || raw.subServer || '');
  const subServer = String(raw.subServer && raw.subServer !== raw.server ? raw.subServer : '');
  const size = String(raw.size || '');
  const streamType = String(raw.streamType || (isHls ? 'Adaptive HLS' : (isDash ? 'Adaptive DASH' : 'Direct ' + format)));

  let score = qualityScore(quality);
  if (raw.hdrType) score += 20;
  if (audio.isMulti) score += 15;
  if (isHls) score += 10;
  if (/remux/i.test(combinedText)) score += 12;
  if (/hevc|x265|h\.?265/i.test(combinedText)) score += 6;
  if (typeof raw.priority === 'number') score += Math.max(0, 10 - raw.priority);

  return {
    name: String(raw.name || raw.title || (provider + ' ' + quality)),
    title: String(raw.title || raw.name || ''),
    description: String(raw.description || ''),
    url,
    quality,
    type: isHls ? 'm3u8' : (isDash ? 'mpd' : 'mp4'),
    format,
    streamType,
    isAdaptive: Boolean(raw.isAdaptive || isHls || isDash),
    size,
    provider,
    server,
    subServer,
    audioBadge: audio.badge,
    audioTag: audio.tag,
    isMultiAudio: audio.isMulti,
    tags: tags.slice(0, 6),
    headers,
    subtitles,
    score
  };
}

const TIMEOUT_MS = Number(callArgs.timeoutMs) || 18000;

async function main() {
  const fallbackProvider = String(callArgs.scraperId || pluginPath.split('/').pop().replace(/\.js$/, ''));
  const code = readFileSync(pluginPath, 'utf8');

  // Inject __CALL_ARGS__ globally before loading plugin (QuickJS contract)
  globalThis.__CALL_ARGS__ = callArgs;
  globalThis.SCRAPER_ID = fallbackProvider;
  globalThis.SCRAPER_SETTINGS = callArgs.scraperSettings || {};
  globalThis.TMDB_API_KEY = callArgs.tmdbApiKey || '';

  // Silence plugin console output so stdout remains pure JSON
  const origLog = console.log;
  const origErr = console.error;
  const origWarn = console.warn;
  console.log = () => {};
  console.warn = () => {};
  console.error = () => {};

  const req = createRequire(pluginPath);
  let mod;
  try {
    mod = req(pluginPath);
  } catch {
    // Fallback for plugins that expect browser globalThis / module.exports without CJS file resolution quirks
    const sandboxModule = { exports: {} };
    globalThis.module = sandboxModule;
    globalThis.exports = sandboxModule.exports;
    vm.runInThisContext(code, { filename: pluginPath });
    mod = sandboxModule.exports;
  }

  const getStreams = (mod && typeof mod.getStreams === 'function')
    ? mod.getStreams
    : (typeof globalThis.getStreams === 'function' ? globalThis.getStreams : null);

  if (!getStreams) {
    console.log = origLog;
    process.stdout.write(JSON.stringify({ ok: false, provider: fallbackProvider, error: 'getStreams not exported', streams: [] }) + '\n');
    return;
  }

  const tmdbId = String(callArgs.tmdbId || callArgs.id || callArgs.imdbId || '');
  const mediaType = String(callArgs.mediaType || 'movie');
  const season = callArgs.season == null ? undefined : Number(callArgs.season);
  const episode = callArgs.episode == null ? undefined : Number(callArgs.episode);

  const runPromise = (async () => {
    let res = await getStreams(tmdbId, mediaType, season, episode, callArgs);
    if ((!Array.isArray(res) || res.length === 0) && (mediaType === 'tv' || mediaType === 'anime')) {
      const alt = mediaType === 'tv' ? 'anime' : 'tv';
      try {
        const altRes = await getStreams(tmdbId, alt, season, episode, callArgs);
        if (Array.isArray(altRes) && altRes.length > 0) res = altRes;
      } catch {}
    }
    return Array.isArray(res) ? res : [];
  })();

  let timer;
  const timeoutPromise = new Promise((_, reject) => {
    timer = setTimeout(() => reject(new Error('timeout')), TIMEOUT_MS);
  });

  let rawStreams = [];
  let timedOut = false;
  let errorMsg = '';
  try {
    rawStreams = await Promise.race([runPromise, timeoutPromise]);
  } catch (err) {
    if (err && err.message === 'timeout') timedOut = true;
    errorMsg = err && err.message ? err.message : String(err);
  } finally {
    clearTimeout(timer);
  }

  const seen = new Set();
  const normalized = [];
  for (const raw of rawStreams) {
    const item = normalizeStream(raw, fallbackProvider);
    if (!item) continue;
    const key = item.url + '|' + item.quality;
    if (seen.has(key)) continue;
    seen.add(key);
    normalized.push(item);
  }
  normalized.sort((a, b) => b.score - a.score);

  console.log = origLog;
  console.warn = origWarn;
  console.error = origErr;

  const payload = JSON.stringify({
    ok: !timedOut && !errorMsg,
    provider: fallbackProvider,
    timedOut,
    error: errorMsg,
    streams: normalized
  }) + '\n';

  // Wait for stdout pipe flush before exiting (prevents truncation > 64KB)
  process.stdout.write(payload, () => process.exit(0));
}

main().catch((err) => {
  const payload = JSON.stringify({ ok: false, error: String(err && err.message ? err.message : err), streams: [] }) + '\n';
  process.stdout.write(payload, () => process.exit(0));
});
