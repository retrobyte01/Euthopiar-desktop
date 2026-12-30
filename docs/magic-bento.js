/*
 * MagicBento — Vanilla JS port of the React Bits <MagicBento /> component.
 * Preserves spotlight follow, cross-card border glow, click wave ring,
 * replayable card visuals, staggered reveal, and responsive columns.
 */
(function (global) {
  'use strict';

  const THEMES = {
    dark: {
      '--mb-surface': 'linear-gradient(180deg, rgba(38, 35, 32, 0.92) 0%, rgba(25, 24, 23, 0.95) 100%)',
      '--mb-edge': 'rgba(236, 230, 220, 0.10)',
      '--mb-highlight': 'rgba(255, 250, 242, 0.11)',
      '--mb-shadow': '0 24px 48px -28px rgba(0, 0, 0, 0.85), 0 8px 18px -12px rgba(0, 0, 0, 0.6)',
      '--mb-tile': 'linear-gradient(180deg, #35312c 0%, #262320 100%)',
      '--mb-tile-edge': 'rgba(236, 230, 220, 0.09)',
      '--mb-tile-highlight': 'rgba(255, 250, 242, 0.12)',
      '--mb-tile-shadow': '0 4px 10px -4px rgba(0, 0, 0, 0.7)',
      '--mb-well': 'rgba(255, 250, 242, 0.03)',
      '--mb-well-edge': 'rgba(236, 230, 220, 0.07)',
      '--mb-ink': '#efebe2',
      '--mb-muted': 'rgba(239, 235, 226, 0.64)',
      '--mb-faint': 'rgba(239, 235, 226, 0.30)',
      '--mb-line': 'rgba(239, 235, 226, 0.12)',
      '--mb-focus': 'rgba(217, 119, 87, 0.65)',
      '--mb-glow-alpha': 0.9,
      '--mb-spot-alpha': 0.10
    }
  };

  const clamp = (v, min, max) => Math.min(max, Math.max(min, v));

  function parseRgb(value) {
    if (!value) return [217, 119, 87];
    const hex = /^#?([0-9a-f]{3}|[0-9a-f]{6})$/i.exec(String(value).trim());
    if (hex) {
      const full = hex[1].length === 3 ? hex[1].replace(/./g, d => d + d) : hex[1];
      return [0, 2, 4].map(i => parseInt(full.slice(i, i + 2), 16));
    }
    return [217, 119, 87];
  }

  function inkFor(rgb) {
    const [r, g, b] = rgb.map(c => c / 255);
    return 0.2126 * r + 0.7152 * g + 0.0722 * b > 0.55 ? '#191918' : '#ffffff';
  }

  const REPLAY = new Set([
    'magic-bento-draw', 'magic-bento-fade', 'magic-bento-grow', 'magic-bento-pop',
    'magic-bento-wait', 'magic-bento-run', 'magic-bento-check', 'magic-bento-rail',
    'magic-bento-switch-track', 'magic-bento-switch-knob'
  ]);
  const FLOW = new Set(['magic-bento-wait', 'magic-bento-run', 'magic-bento-check', 'magic-bento-rail', 'magic-bento-fade']);

  const CHECK_SVG = `<svg width="11" height="11" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"><path d="M5 13l4 4L19 7"/></svg>`;

  function buildVisual(kind) {
    if (kind === 'cpu') {
      return `
        <div class="magic-bento__chart">
          <div class="magic-bento__figure">
            <span class="magic-bento__figure-value">0.3%</span>
            <span class="magic-bento__figure-note">idle CPU · 247 MB</span>
          </div>
          <div class="magic-bento__plot">
            <svg viewBox="0 0 200 72" preserveAspectRatio="none" aria-hidden="true">
              <path class="magic-bento__chart-area" d="M0,12 C30,14 55,22 80,38 C105,54 140,62 200,64 L200,72 L0,72 Z"/>
              <path class="magic-bento__chart-line" pathLength="1" d="M0,12 C30,14 55,22 80,38 C105,54 140,62 200,64"/>
            </svg>
          </div>
        </div>`;
    }
    if (kind === 'search') {
      const bars = [38, 52, 46, 68, 82, 74, 94];
      return `
        <div class="magic-bento__bars">
          <div class="magic-bento__figure">
            <span class="magic-bento__figure-value">380ms</span>
            <span class="magic-bento__figure-note">fallback ready</span>
          </div>
          <div class="magic-bento__bars-plot">
            ${bars.map((h, i) => `<span class="magic-bento__bar" ${h === 94 ? 'data-peak' : ''} style="--h:${h / 100};--i:${i}"></span>`).join('')}
          </div>
        </div>`;
    }
    if (kind === 'vlc') {
      const steps = [
        { label: 'Encode subtitle MRLs', time: 'UTF-8' },
        { label: 'Forward UA & Referer', time: 'HTTP' },
        { label: 'Probe --avcodec-hw', time: 'auto' },
        { label: 'Attach oldrc progress', time: '3s' }
      ];
      return `
        <div class="magic-bento__flow" style="--n:${steps.length}">
          <div class="magic-bento__flow-trigger magic-bento__tile">
            <span class="magic-bento__flow-glyph">
              <svg width="14" height="14" viewBox="0 0 24 24" fill="currentColor"><path d="M8 5v14l11-7z"/></svg>
            </span>
            <span class="magic-bento__flow-copy">
              <span class="magic-bento__flow-name">VLC Media Player 3.x</span>
              <span class="magic-bento__flow-meta">--play-and-exit --extraintf=oldrc</span>
            </span>
          </div>
          <ol class="magic-bento__steps magic-bento__well">
            <span class="magic-bento__rail" aria-hidden="true"><span class="magic-bento__rail-fill"></span></span>
            ${steps.map((s, i) => `
              <li class="magic-bento__step" style="--i:${i}">
                <span class="magic-bento__status">
                  <span class="magic-bento__pending"></span>
                  <span class="magic-bento__spinner"></span>
                  <span class="magic-bento__done">${CHECK_SVG}</span>
                </span>
                ${s.label}
                <span class="magic-bento__step-time">${s.time}</span>
              </li>`).join('')}
          </ol>
        </div>`;
    }
    if (kind === 'plugins') {
      const nodes = [
        { x: '17%', y: '24%', t: 'JS' },
        { x: '83%', y: '24%', t: 'TMDB' },
        { x: '17%', y: '78%', t: 'VTT' },
        { x: '83%', y: '78%', t: 'M3U8' }
      ];
      return `
        <div class="magic-bento__hub">
          <svg class="magic-bento__hub-links" viewBox="0 0 100 100" preserveAspectRatio="none" aria-hidden="true">
            ${nodes.map(n => `<line x1="${parseFloat(n.x)}" y1="${parseFloat(n.y)}" x2="50" y2="51" pathLength="1"/>`).join('')}
          </svg>
          ${nodes.map((n, i) => `<span class="magic-bento__packet" style="--x:${n.x};--y:${n.y};--i:${i}"></span>`).join('')}
          ${nodes.map((n, i) => `<span class="magic-bento__hub-node magic-bento__tile" style="--x:${n.x};--y:${n.y};--s:34px;--i:${i + 1};font-size:9px;font-weight:700;letter-spacing:0.04em">${n.t}</span>`).join('')}
          <span class="magic-bento__hub-node magic-bento__tile" style="--x:50%;--y:51%;--s:44px;--i:0;font-size:10px;font-weight:800;color:rgb(var(--mb-accent-rgb))">NODE</span>
        </div>`;
    }
    if (kind === 'glass') {
      return `
        <div class="magic-bento__shield">
          <div class="magic-bento__setting magic-bento__tile"><span>Liquid Blur</span><span class="magic-bento__switch" style="--i:0"></span></div>
          <div class="magic-bento__setting magic-bento__tile"><span>2× Wheel Scroll</span><span class="magic-bento__switch" style="--i:1"></span></div>
        </div>`;
    }
    if (kind === 'privacy') {
      return `
        <div class="magic-bento__shield">
          <div class="magic-bento__setting magic-bento__tile"><span>Local JSON</span><span class="magic-bento__switch" style="--i:0"></span></div>
          <div class="magic-bento__setting magic-bento__tile"><span>No Login</span><span class="magic-bento__switch" style="--i:1"></span></div>
        </div>`;
    }
    return '';
  }

  function MagicBento(container, options) {
    const root = typeof container === 'string' ? document.querySelector(container) : container;
    if (!root) return null;

    const opts = Object.assign({
      items: [],
      columns: 4,
      rowHeight: 200,
      gap: 12,
      radius: 20,
      theme: 'dark',
      glowColor: '#D97757',
      textAutoHide: true,
      enableBorderGlow: true,
      enableSpotlight: true,
      spotlightRadius: 300,
      enableTilt: false,
      enableMagnetism: false,
      clickEffect: true,
      intro: true,
      disableAnimations: false
    }, options || {});

    const glow = parseRgb(opts.glowColor);
    const reduced = window.matchMedia('(prefers-reduced-motion: reduce)').matches;
    const motion = !opts.disableAnimations && !reduced;
    const playIntro = motion && opts.intro;
    const corner = Math.max(0, opts.radius);
    const baseCols = Math.max(1, Math.round(opts.columns));
    const gap = Math.max(0, opts.gap);
    let cols = baseCols;

    root.className = 'magic-bento';
    if (opts.textAutoHide) root.setAttribute('data-autohide', '');
    if (motion) root.setAttribute('data-motion', '');
    if (playIntro) root.setAttribute('data-intro', '');

    const themeVars = THEMES[opts.theme] || THEMES.dark;
    Object.entries(themeVars).forEach(([k, v]) => root.style.setProperty(k, v));
    root.style.setProperty('--mb-glow-rgb', glow.join(', '));
    root.style.setProperty('--mb-accent-rgb', glow.join(', '));
    root.style.setProperty('--mb-accent-ink', inkFor(glow));
    root.style.setProperty('--mb-radius', `${corner}px`);
    root.style.setProperty('--mb-inner-radius', `${Math.round(clamp(corner * 0.5, 6, 12))}px`);
    root.style.setProperty('--mb-pad', `${Math.round(clamp(corner * 0.85, 14, 20))}px`);
    root.style.setProperty('--mb-spot-size', `${Math.max(40, opts.spotlightRadius)}px`);
    root.style.setProperty('--mb-border-size', `${Math.round(Math.max(40, opts.spotlightRadius) * 0.75)}px`);
    root.style.gap = `${gap}px`;

    const cellEls = [];
    const cardEls = [];

    root.innerHTML = '';
    opts.items.forEach((item, index) => {
      const cell = document.createElement('div');
      cell.className = 'magic-bento__cell';
      cell.dataset.colSpan = String(Math.max(1, Math.round(item.colSpan || 1)));
      cell.dataset.rowSpan = String(Math.max(1, Math.round(item.rowSpan || 1)));

      const card = document.createElement('div');
      card.className = 'magic-bento__card';
      card.setAttribute('data-clickable', '');
      card.setAttribute('role', 'button');
      card.setAttribute('tabindex', '0');
      card.innerHTML = `
        ${opts.enableSpotlight ? '<span class="magic-bento__light"></span>' : ''}
        <div class="magic-bento__content">
          ${item.label ? `<div class="magic-bento__header"><span class="magic-bento__icon">◆</span><span class="magic-bento__label">${item.label}</span></div>` : ''}
          ${item.visual ? `<div class="magic-bento__visual" aria-hidden="true">${buildVisual(item.visual)}</div>` : ''}
          <div class="magic-bento__text">
            <h3 class="magic-bento__title">${item.title || ''}</h3>
            <p class="magic-bento__description">${item.description || ''}</p>
          </div>
        </div>
        <span class="magic-bento__rim"></span>
        <span class="magic-bento__border"></span>
      `;
      cell.appendChild(card);
      root.appendChild(cell);
      cellEls.push(cell);
      cardEls.push(card);
    });

    function applyGrid() {
      const width = root.clientWidth || 960;
      const cellW = c => (width - gap * (c - 1)) / c;
      cols = cellW(baseCols) >= 150 ? baseCols : (baseCols >= 2 && cellW(2) >= 200 ? 2 : 1);
      root.style.gridTemplateColumns = `repeat(${cols}, minmax(0, 1fr))`;
      root.style.gridAutoRows = cols === 1 ? `minmax(${opts.rowHeight}px, auto)` : `${opts.rowHeight}px`;
      cellEls.forEach(cell => {
        const cs = Math.min(cols, Number(cell.dataset.colSpan || 1));
        const rs = Number(cell.dataset.rowSpan || 1);
        cell.style.gridColumn = `span ${cs}`;
        cell.style.gridRow = `span ${rs}`;
      });
    }
    applyGrid();

    const pointer = { x: -1e5, y: -1e5, inside: false, down: -1 };
    const light = { x: -1e5, y: -1e5, near: 0, ready: false };
    const states = cardEls.map(() => ({ hot: 0, press: 1, vpress: 0, active: false, written: {} }));
    const wave = { x: 0, y: 0, t: -1, duration: 1.1, reach: 800 };
    const lastFlow = [];
    let rects = [];
    let bounds = null;
    let dirty = true;
    let raf = 0;
    let last = 0;
    let visible = true;
    let entered = !playIntro;

    function measure() {
      dirty = false;
      bounds = root.getBoundingClientRect();
      rects = cellEls.map(c => c.getBoundingClientRect());
    }

    function write(el, st, name, val) {
      if (st.written[name] === val) return;
      st.written[name] = val;
      el.style.setProperty(name, val);
    }

    function replay(card, filter) {
      if (!motion || !card.getAnimations) return;
      for (const anim of card.getAnimations({ subtree: true })) {
        const name = anim.animationName || '';
        const timing = anim.effect?.getTiming?.();
        if (!filter.has(name) || (timing && timing.iterations === Infinity)) continue;
        anim.currentTime = 0;
        anim.play();
      }
    }

    function startWave(x, y, dur) {
      if (!motion || !bounds) return;
      wave.x = x;
      wave.y = y;
      wave.t = 0;
      wave.duration = dur;
      wave.reach = Math.max(
        Math.hypot(x - bounds.left, y - bounds.top),
        Math.hypot(x - bounds.right, y - bounds.top),
        Math.hypot(x - bounds.left, y - bounds.bottom),
        Math.hypot(x - bounds.right, y - bounds.bottom)
      ) + 140;
    }

    function frame(now) {
      raf = 0;
      const dt = Math.min(0.05, (now - last) / 1000 || 0);
      last = now;
      if (dirty) measure();
      let busy = false;

      const margin = opts.spotlightRadius * 0.5;
      const near = pointer.inside && bounds &&
        pointer.x > bounds.left - margin && pointer.x < bounds.right + margin &&
        pointer.y > bounds.top - margin && pointer.y < bounds.bottom + margin ? 1 : 0;

      if (!light.ready && near) {
        light.x = pointer.x;
        light.y = pointer.y;
        light.ready = true;
      }
      const follow = 1 - Math.exp(-dt / 0.05);
      light.x += (pointer.x - light.x) * follow;
      light.y += (pointer.y - light.y) * follow;
      const fade = 1 - Math.exp(-dt / (near > light.near ? 0.12 : 0.4));
      light.near += (near - light.near) * fade;
      if (Math.abs(near - light.near) < 0.002) light.near = near; else busy = true;
      if (Math.abs(pointer.x - light.x) + Math.abs(pointer.y - light.y) > 0.3) busy = true;

      let wr = 0, wa = 0;
      if (wave.t >= 0) {
        wave.t += dt;
        const p = Math.min(1, wave.t / wave.duration);
        wr = wave.reach * (1 - Math.pow(1 - p, 2.2));
        wa = Math.pow(1 - p, 1.3);
        if (p >= 1) { wave.t = -1; wa = 0; } else busy = true;
      }

      cardEls.forEach((card, i) => {
        const rect = rects[i];
        const st = states[i];
        const lx = light.x - rect.left;
        const ly = light.y - rect.top;
        const px = pointer.x - rect.left;
        const py = pointer.y - rect.top;
        const inside = pointer.inside && entered && px >= 0 && py >= 0 && px <= rect.width && py <= rect.height;

        if (inside !== st.active) {
          st.active = inside;
          if (inside) {
            card.setAttribute('data-active', '');
            if (now - (lastFlow[i] || -1e9) > 3200 && card.querySelector('.magic-bento__steps')) {
              lastFlow[i] = now;
              replay(card, FLOW);
            }
          } else card.removeAttribute('data-active');
        }

        const hotT = inside && opts.enableSpotlight ? 1 : 0;
        st.hot += (hotT - st.hot) * (1 - Math.exp(-dt / (hotT > st.hot ? 0.14 : 0.32)));
        if (Math.abs(hotT - st.hot) < 0.002) st.hot = hotT; else busy = true;

        const pt = pointer.down === i && opts.clickEffect && motion ? 0.985 : 1;
        st.vpress += (420 * (pt - st.press) - 28 * st.vpress) * dt;
        st.press += st.vpress * dt;
        if (Math.abs(pt - st.press) < 0.0005 && Math.abs(st.vpress) < 0.005) { st.press = pt; st.vpress = 0; } else busy = true;

        write(card, st, '--mb-x', `${lx.toFixed(1)}px`);
        write(card, st, '--mb-y', `${ly.toFixed(1)}px`);
        write(card, st, '--mb-near', (opts.enableBorderGlow ? light.near : 0).toFixed(3));
        write(card, st, '--mb-hot', st.hot.toFixed(3));
        write(card, st, '--mb-press', st.press.toFixed(4));
        write(card, st, '--mb-wx', `${(wave.x - rect.left).toFixed(1)}px`);
        write(card, st, '--mb-wy', `${(wave.y - rect.top).toFixed(1)}px`);
        write(card, st, '--mb-wr', `${wr.toFixed(1)}px`);
        write(card, st, '--mb-wa', wa.toFixed(3));
      });

      if (busy && visible) raf = requestAnimationFrame(frame);
    }

    function wake() {
      if (raf || !visible) return;
      last = performance.now();
      raf = requestAnimationFrame(frame);
    }

    const idxOf = t => {
      if (!(t instanceof Element)) return -1;
      const c = t.closest('.magic-bento__card');
      return c ? cardEls.indexOf(c) : -1;
    };

    window.addEventListener('pointermove', e => { pointer.x = e.clientX; pointer.y = e.clientY; pointer.inside = true; wake(); }, { passive: true });
    window.addEventListener('pointerdown', e => { pointer.x = e.clientX; pointer.y = e.clientY; pointer.inside = true; pointer.down = idxOf(e.target); wake(); }, { passive: true });
    window.addEventListener('pointerup', () => { pointer.down = -1; wake(); }, { passive: true });
    window.addEventListener('pointercancel', () => { pointer.down = -1; wake(); }, { passive: true });
    document.addEventListener('pointerout', e => { if (!e.relatedTarget) { pointer.inside = false; pointer.down = -1; wake(); } });
    window.addEventListener('scroll', () => { dirty = true; wake(); }, { passive: true, capture: true });
    window.addEventListener('resize', () => { applyGrid(); dirty = true; wake(); }, { passive: true });

    root.addEventListener('click', e => {
      const i = idxOf(e.target);
      const card = cardEls[i];
      if (!card || !opts.clickEffect) return;
      if (dirty) measure();
      const r = card.getBoundingClientRect();
      const x = e.detail === 0 ? r.left + r.width / 2 : e.clientX;
      const y = e.detail === 0 ? r.top + r.height / 2 : e.clientY;
      startWave(x, y, 1.1);
      replay(card, REPLAY);
      lastFlow[i] = performance.now();
      wake();
    });

    root.addEventListener('keydown', e => {
      if (e.key !== 'Enter' && e.key !== ' ') return;
      const card = cardEls[idxOf(e.target)];
      if (!card) return;
      e.preventDefault();
      card.click();
    });

    const enter = () => {
      entered = true;
      cellEls.forEach((cell, i) => {
        cell.style.setProperty('--mb-delay', `${i * 80}ms`);
        cell.dataset.state = 'in';
      });
      if (dirty) measure();
      setTimeout(() => { if (bounds) startWave(bounds.left, bounds.top, 1.7); wake(); }, 260);
      setTimeout(() => { cellEls.forEach(c => c.style.setProperty('--mb-delay', '0ms')); }, cellEls.length * 80 + 2600);
      wake();
    };

    if (playIntro && typeof IntersectionObserver !== 'undefined') {
      const gate = new IntersectionObserver((entries, obs) => {
        if (!entries.some(en => en.isIntersecting)) return;
        obs.disconnect();
        enter();
      }, { threshold: 0.15 });
      gate.observe(root);
    } else {
      cellEls.forEach(c => { c.style.setProperty('--mb-delay', '0ms'); c.dataset.state = 'in'; });
    }

    const vis = new IntersectionObserver(entries => {
      visible = entries.some(en => en.isIntersecting);
      if (visible) { dirty = true; wake(); }
    });
    vis.observe(root);
  }

  global.MagicBento = MagicBento;
})(window);
