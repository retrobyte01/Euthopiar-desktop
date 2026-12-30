/*
 * LiquidDrag — Zero-dependency WebGL liquid-glass drag carousel.
 * Mirrors the API/feel of a liquid drag showcase (distortion, RGB dispersion,
 * specular glass sheen, pointer drag, inertia snap, keyboard arrows, looping).
 * Automatically sleeps rAF when idle to keep CPU/GPU usage near zero.
 */
(function (global) {
  "use strict";

  const VERT_SRC = `
    attribute vec2 aPos;
    varying vec2 vUv;
    void main() {
      vUv = aPos * 0.5 + 0.5;
      gl_Position = vec4(aPos, 0.0, 1.0);
    }
  `;

  const FRAG_SRC = `
    precision highp float;
    varying vec2 vUv;

    uniform sampler2D uTexA;
    uniform sampler2D uTexB;
    uniform vec2 uRes;
    uniform vec2 uSizeA;
    uniform vec2 uSizeB;
    uniform vec3 uBgA;
    uniform vec3 uBgB;
    uniform float uProgress;
    uniform float uDir;
    uniform float uVelocity;
    uniform float uDistortion;
    uniform float uDispersion;
    uniform float uShine;
    uniform float uImageSize;
    uniform float uRotate;
    uniform float uTime;
    uniform vec2 uPointer;
    uniform float uPointerActive;

    vec2 fitUv(vec2 uv, vec2 res, vec2 imgSize, float scale, float rot) {
      vec2 p = (uv - 0.5) * res;
      if (abs(rot) > 0.0001) {
        float c = cos(rot), s = sin(rot);
        p = mat2(c, -s, s, c) * p;
      }
      float resAspect = res.x / max(res.y, 1.0);
      float imgAspect = imgSize.x / max(imgSize.y, 1.0);
      vec2 box;
      if (imgAspect > resAspect) {
        box = vec2(res.x * scale, (res.x * scale) / max(imgAspect, 0.001));
      } else {
        box = vec2(res.y * scale * imgAspect, res.y * scale);
      }
      return p / max(box, vec2(1.0)) + 0.5;
    }

    float roundedMask(vec2 uv, vec2 sizePx, float radiusPx) {
      vec2 p = (uv - 0.5) * sizePx;
      vec2 q = abs(p) - (sizePx * 0.5 - radiusPx);
      float d = length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - radiusPx;
      return 1.0 - smoothstep(-1.0, 1.2, d);
    }

    vec4 sampleCard(sampler2D tex, vec2 uv, vec2 imgSize, float scale, float rot, vec3 bg, float shiftCh) {
      vec2 cuv = fitUv(uv, uRes, imgSize, scale, rot);
      vec2 uvR = cuv + vec2(shiftCh, 0.0);
      vec2 uvG = cuv;
      vec2 uvB = cuv - vec2(shiftCh, 0.0);

      vec2 cardPx = vec2(min(uRes.x * scale, uRes.y * scale * (imgSize.x / max(imgSize.y, 1.0))));
      float imgAspect = imgSize.x / max(imgSize.y, 1.0);
      cardPx.y = cardPx.x / max(imgAspect, 0.001);
      float mask = roundedMask(cuv, cardPx, 18.0);

      vec3 col = vec3(
        texture2D(tex, clamp(uvR, 0.0, 1.0)).r,
        texture2D(tex, clamp(uvG, 0.0, 1.0)).g,
        texture2D(tex, clamp(uvB, 0.0, 1.0)).b
      );
      return vec4(mix(bg, col, mask), mask);
    }

    void main() {
      vec2 uv = vec2(vUv.x, 1.0 - vUv.y);
      float p = clamp(uProgress, 0.0, 1.0);
      float energy = sin(p * 3.14159265);
      float velMag = clamp(abs(uVelocity), 0.0, 1.5);
      float warpAmt = (energy * 0.85 + velMag * 0.55) * uDistortion;

      // Subtle pointer-centered liquid lens ripple when hovering/dragging
      vec2 toPtr = uv - uPointer;
      float aspect = uRes.x / max(uRes.y, 1.0);
      vec2 ptrScaled = vec2(toPtr.x * aspect, toPtr.y);
      float ptrDist = length(ptrScaled);
      float lens = exp(-ptrDist * ptrDist * 8.0) * uPointerActive * (0.012 + velMag * 0.025) * uDistortion;
      vec2 lensOffset = normalize(toPtr + vec2(0.0001)) * lens * -1.0;

      // Flowing wave distortion along slide drag direction
      float wave = sin(uv.y * 8.0 + uTime * 2.4 + p * 6.28318 * uDir) * 0.014 * warpAmt;
      float curve = (0.5 - abs(uv.y - 0.5)) * 2.0;
      float stretch = curve * curve * 0.055 * warpAmt * sign(uDir == 0.0 ? 1.0 : uDir);

      // Liquid glass seam separating outgoing & incoming slides
      float easedP = p * p * (3.0 - 2.0 * p);
      vec2 baseUv = uv + lensOffset;
      vec2 uvA = vec2(baseUv.x + easedP * uDir * 0.92 + wave + stretch, baseUv.y + wave * 0.35);
      vec2 uvB = vec2(baseUv.x - (1.0 - easedP) * uDir * 0.92 + wave - stretch, baseUv.y - wave * 0.35);

      float rotA = uRotate * (-easedP * uDir * 0.06);
      float rotB = uRotate * ((1.0 - easedP) * uDir * 0.06);

      float caShift = (0.0045 * warpAmt + lens * 0.65) * uDispersion;

      vec3 bg = mix(uBgA, uBgB, easedP);
      // Warm ambient terracotta halo matching the app backdrop
      float halo = exp(-length((uv - vec2(0.5, 0.45)) * vec2(1.2, 1.5)) * 2.1);
      vec3 glowBg = bg + vec3(0.075, 0.032, 0.018) * halo;

      vec4 sampleA = sampleCard(uTexA, uvA, uSizeA, uImageSize * (1.0 - 0.04 * easedP), rotA, glowBg, caShift);
      vec4 sampleB = sampleCard(uTexB, uvB, uSizeB, uImageSize * (0.96 + 0.04 * easedP), rotB, glowBg, caShift);

      // Soft liquid cross-dissolve driven by horizontal slide position (zero bleed at p=0/p=1)
      float band = 0.01 + 0.18 * energy;
      float split = (uDir >= 0.0) ? mix(1.0 + band, -band, easedP) : mix(-band, 1.0 + band, easedP);
      float edgeWave = sin(uv.y * 7.0 + uTime * 2.0) * 0.035 * warpAmt;
      float mixFactor = smoothstep(split - band, split + band, uv.x + edgeWave);
      if (uDir < 0.0) {
        mixFactor = 1.0 - mixFactor;
      }

      vec3 outCol = mix(sampleA.rgb, sampleB.rgb, mixFactor);

      // Specular glass shine sweeping across the viewport during drag/transition
      float sweepPos = mix(-0.3, 1.3, easedP);
      float diag = (uv.x * 0.78 + uv.y * 0.22);
      float sheen = exp(-pow((diag - sweepPos) * 5.2, 2.0)) * energy * 0.22 * uShine;
      float ptrSheen = exp(-ptrDist * ptrDist * 14.0) * uPointerActive * 0.11 * uShine;
      outCol += vec3(1.0, 0.94, 0.89) * (sheen + ptrSheen);

      // Subtle warm edge refraction rim along top/bottom
      float rim = smoothstep(0.025, 0.0, uv.y) * 0.08 + smoothstep(0.975, 1.0, uv.y) * 0.05;
      outCol += vec3(0.95, 0.72, 0.60) * rim * uShine;

      gl_FragColor = vec4(clamp(outCol, 0.0, 1.0), 1.0);
    }
  `;

  function hexToRgb(hex) {
    const clean = (hex || "#191918").replace("#", "").trim();
    const full = clean.length === 3
      ? clean.split("").map((c) => c + c).join("")
      : clean.padEnd(6, "0").slice(0, 6);
    const n = parseInt(full, 16);
    return [((n >> 16) & 255) / 255, ((n >> 8) & 255) / 255, (n & 255) / 255];
  }

  function compileShader(gl, type, src) {
    const sh = gl.createShader(type);
    gl.shaderSource(sh, src);
    gl.compileShader(sh);
    if (!gl.getShaderParameter(sh, gl.COMPILE_STATUS)) {
      console.warn("LiquidDrag shader error:", gl.getShaderInfoLog(sh));
      gl.deleteShader(sh);
      return null;
    }
    return sh;
  }

  function LiquidDrag(container, options) {
    this.el = typeof container === "string" ? document.querySelector(container) : container;
    this.opts = Object.assign({
      items: [],
      initialIndex: 0,
      duration: 0.85,
      dragSensitivity: 1,
      distortion: 1,
      dispersion: 1,
      shine: 1,
      titleSize: 1,
      imageSize: 0.94,
      rotateImages: false,
      fontFamily: "Inter, Helvetica Neue, Arial, sans-serif",
      fontWeight: 600,
      maxDpr: 2,
      draggable: true,
      keyboard: true,
      showArrows: true,
      loop: true,
      onChange: null,
      onSelect: null
    }, options || {});

    this.items = this.opts.items;
    this.count = this.items.length;
    this.index = Math.max(0, Math.min(this.count - 1, this.opts.initialIndex || 0));
    this.targetIndex = this.index;
    this.progress = 0;
    this.dir = 1;
    this.velocity = 0;
    this.animating = false;
    this.animStart = 0;
    this.animFrom = 0;
    this.animTo = 0;
    this.rafId = null;
    this.lastTime = 0;

    this.pointerX = 0.5;
    this.pointerY = 0.5;
    this.pointerActive = 0;
    this.pointerTarget = 0;
    this.dragging = false;
    this.dragStartX = 0;
    this.dragLastX = 0;
    this.dragLastT = 0;
    this.dragDelta = 0;
    this.dragMoved = false;

    this.textures = [];
    this.sizes = [];
    this.useWebGL = false;

    if (!this.el || this.count === 0) return;
    this._buildDom();
    this._initGL();
    this._bindEvents();
    this._emitChange();
    this._scheduleFrame();
  }

  LiquidDrag.prototype._buildDom = function () {
    this.el.classList.add("ld-stage");
    this.el.setAttribute("tabindex", "0");
    this.el.setAttribute("role", "region");
    this.el.setAttribute("aria-label", "Liquid drag screenshot showcase");
    this.el.innerHTML = "";

    this.canvas = document.createElement("canvas");
    this.canvas.className = "ld-canvas";
    this.el.appendChild(this.canvas);

    this.fallbackImg = document.createElement("img");
    this.fallbackImg.className = "ld-fallback";
    this.fallbackImg.alt = this.items[this.index].title || "";
    this.fallbackImg.src = this.items[this.index].image;
    this.fallbackImg.style.display = "none";
    this.el.appendChild(this.fallbackImg);

    this.captionBar = document.createElement("div");
    this.captionBar.className = "ld-caption";
    this.titleEl = document.createElement("span");
    this.titleEl.className = "ld-title";
    this.titleEl.style.fontFamily = this.opts.fontFamily;
    this.titleEl.style.fontWeight = String(this.opts.fontWeight);
    this.titleEl.style.fontSize = (0.98 * this.opts.titleSize) + "rem";
    this.counterEl = document.createElement("span");
    this.counterEl.className = "ld-counter";
    this.captionBar.appendChild(this.titleEl);
    this.captionBar.appendChild(this.counterEl);
    this.el.appendChild(this.captionBar);

    if (this.opts.showArrows && this.count > 1) {
      this.prevBtn = document.createElement("button");
      this.prevBtn.type = "button";
      this.prevBtn.className = "ld-arrow ld-prev";
      this.prevBtn.setAttribute("aria-label", "Previous screenshot");
      this.prevBtn.textContent = "‹";
      this.prevBtn.addEventListener("click", (e) => { e.stopPropagation(); this.prev(); });

      this.nextBtn = document.createElement("button");
      this.nextBtn.type = "button";
      this.nextBtn.className = "ld-arrow ld-next";
      this.nextBtn.setAttribute("aria-label", "Next screenshot");
      this.nextBtn.textContent = "›";
      this.nextBtn.addEventListener("click", (e) => { e.stopPropagation(); this.next(); });

      this.el.appendChild(this.prevBtn);
      this.el.appendChild(this.nextBtn);
    }

    this.hintEl = document.createElement("div");
    this.hintEl.className = "ld-hint";
    this.hintEl.textContent = "Drag or swipe · Click to enlarge";
    this.el.appendChild(this.hintEl);
  };

  LiquidDrag.prototype._initGL = function () {
    const gl = this.canvas.getContext("webgl", { alpha: false, antialias: true, powerPreference: "default" })
            || this.canvas.getContext("experimental-webgl");
    if (!gl) {
      this.useWebGL = false;
      this.canvas.style.display = "none";
      this.fallbackImg.style.display = "block";
      return;
    }
    this.gl = gl;

    const vs = compileShader(gl, gl.VERTEX_SHADER, VERT_SRC);
    const fs = compileShader(gl, gl.FRAGMENT_SHADER, FRAG_SRC);
    if (!vs || !fs) {
      this.useWebGL = false;
      this.canvas.style.display = "none";
      this.fallbackImg.style.display = "block";
      return;
    }

    const prog = gl.createProgram();
    gl.attachShader(prog, vs);
    gl.attachShader(prog, fs);
    gl.linkProgram(prog);
    if (!gl.getProgramParameter(prog, gl.LINK_STATUS)) {
      this.useWebGL = false;
      this.canvas.style.display = "none";
      this.fallbackImg.style.display = "block";
      return;
    }

    this.program = prog;
    gl.useProgram(prog);

    const buf = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, buf);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]), gl.STATIC_DRAW);
    const loc = gl.getAttribLocation(prog, "aPos");
    gl.enableVertexAttribArray(loc);
    gl.vertexAttribPointer(loc, 2, gl.FLOAT, false, 0, 0);

    const names = [
      "uTexA", "uTexB", "uRes", "uSizeA", "uSizeB", "uBgA", "uBgB",
      "uProgress", "uDir", "uVelocity", "uDistortion", "uDispersion",
      "uShine", "uImageSize", "uRotate", "uTime", "uPointer", "uPointerActive"
    ];
    this.u = {};
    names.forEach((n) => (this.u[n] = gl.getUniformLocation(prog, n)));

    // Seed 1x1 placeholder textures so rendering works immediately before images decode
    this.items.forEach((item, idx) => {
      const tex = gl.createTexture();
      gl.bindTexture(gl.TEXTURE_2D, tex);
      const rgb = hexToRgb(item.background || "#191918").map((v) => Math.round(v * 255));
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, 1, 1, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array([rgb[0], rgb[1], rgb[2], 255]));
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, gl.LINEAR);
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, gl.LINEAR);
      this.textures.push(tex);
      this.sizes.push([16, 9]);

      const img = new Image();
      if (/^https?:\/\//i.test(item.image) && !item.image.startsWith(location.origin)) {
        img.crossOrigin = "anonymous";
      }
      img.onload = () => {
        if (!this.gl) return;
        gl.bindTexture(gl.TEXTURE_2D, tex);
        gl.pixelStorei(gl.UNPACK_FLIP_Y_WEBGL, false);
        gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA, gl.RGBA, gl.UNSIGNED_BYTE, img);
        this.sizes[idx] = [img.naturalWidth || 16, img.naturalHeight || 9];
        this._scheduleFrame();
      };
      img.src = item.image;
    });

    this.useWebGL = true;
    this._resize();
  };

  LiquidDrag.prototype._resize = function () {
    const rect = this.el.getBoundingClientRect();
    if (!rect.width || !rect.height) return;
    if (!this.useWebGL) return;
    const dpr = Math.min(window.devicePixelRatio || 1, this.opts.maxDpr || 2);
    const w = Math.round(rect.width * dpr);
    const h = Math.round(rect.height * dpr);
    if (this.canvas.width !== w || this.canvas.height !== h) {
      this.canvas.width = w;
      this.canvas.height = h;
      this.gl.viewport(0, 0, w, h);
    }
    this._scheduleFrame();
  };

  LiquidDrag.prototype._wrap = function (i) {
    if (this.opts.loop) {
      return ((i % this.count) + this.count) % this.count;
    }
    return Math.max(0, Math.min(this.count - 1, i));
  };

  LiquidDrag.prototype._emitChange = function () {
    const cur = this.items[this.index];
    this.titleEl.textContent = cur.title || "";
    this.counterEl.textContent = (this.index + 1) + " / " + this.count;
    if (!this.useWebGL) {
      this.fallbackImg.src = cur.image;
      this.fallbackImg.alt = cur.title || "";
    }
    if (typeof this.opts.onChange === "function") {
      this.opts.onChange(this.index, cur);
    }
  };

  LiquidDrag.prototype.goTo = function (nextIdx) {
    const target = this._wrap(nextIdx);
    if (target === this.index && !this.dragging && !this.animating) return;
    const forwardDist = (target - this.index + this.count) % this.count;
    const backDist = (this.index - target + this.count) % this.count;
    this.dir = forwardDist <= backDist ? 1 : -1;
    this.targetIndex = target;
    this.animating = true;
    this.animStart = performance.now();
    this.animFrom = 0;
    this.animTo = 1;
    this.velocity = this.dir * 0.9;
    this._scheduleFrame();
  };

  LiquidDrag.prototype.next = function () {
    if (!this.opts.loop && this.index >= this.count - 1) return;
    this.dir = 1;
    this.targetIndex = this._wrap(this.index + 1);
    this.animating = true;
    this.animStart = performance.now();
    this.animFrom = this.progress;
    this.animTo = 1;
    this.velocity = 0.85;
    this._scheduleFrame();
  };

  LiquidDrag.prototype.prev = function () {
    if (!this.opts.loop && this.index <= 0) return;
    this.dir = -1;
    this.targetIndex = this._wrap(this.index - 1);
    this.animating = true;
    this.animStart = performance.now();
    this.animFrom = this.progress;
    this.animTo = 1;
    this.velocity = -0.85;
    this._scheduleFrame();
  };

  LiquidDrag.prototype._bindEvents = function () {
    this._onResize = () => this._resize();
    window.addEventListener("resize", this._onResize);

    if (this.opts.keyboard) {
      this.el.addEventListener("keydown", (e) => {
        if (e.key === "ArrowRight") { e.preventDefault(); this.next(); }
        else if (e.key === "ArrowLeft") { e.preventDefault(); this.prev(); }
      });
    }

    this.el.addEventListener("pointerenter", () => {
      this.pointerTarget = 1;
      this._scheduleFrame();
    });
    this.el.addEventListener("pointerleave", () => {
      this.pointerTarget = 0;
      this._scheduleFrame();
    });
    this.el.addEventListener("pointermove", (e) => {
      const rect = this.el.getBoundingClientRect();
      this.pointerX = (e.clientX - rect.left) / Math.max(rect.width, 1);
      this.pointerY = (e.clientY - rect.top) / Math.max(rect.height, 1);
      this.pointerTarget = 1;

      if (this.dragging && this.opts.draggable) {
        const now = performance.now();
        const dx = e.clientX - this.dragStartX;
        const dt = Math.max(8, now - this.dragLastT);
        const stepDx = e.clientX - this.dragLastX;
        this.dragLastX = e.clientX;
        this.dragLastT = now;
        this.dragDelta = dx;
        if (Math.abs(dx) > 7) this.dragMoved = true;

        const sens = (this.opts.dragSensitivity || 1) / Math.max(rect.width * 0.65, 220);
        const norm = -dx * sens;
        this.dir = norm >= 0 ? 1 : -1;
        this.targetIndex = this._wrap(this.index + this.dir);
        this.progress = Math.min(0.98, Math.abs(norm));
        this.velocity = Math.max(-1.5, Math.min(1.5, (-stepDx / dt) * 1.4));
      }
      this._scheduleFrame();
    });

    if (this.opts.draggable) {
      this.el.addEventListener("pointerdown", (e) => {
        if (e.target.closest("button")) return;
        this.dragging = true;
        this.animating = false;
        this.dragMoved = false;
        this.dragStartX = e.clientX;
        this.dragLastX = e.clientX;
        this.dragLastT = performance.now();
        this.dragDelta = 0;
        this.progress = 0;
        this.el.classList.add("is-dragging");
        try { this.el.setPointerCapture(e.pointerId); } catch {}
        this._scheduleFrame();
      });

      const endDrag = () => {
        if (!this.dragging) return;
        this.dragging = false;
        this.el.classList.remove("is-dragging");

        if (!this.dragMoved) {
          if (typeof this.opts.onSelect === "function") {
            this.opts.onSelect(this.index, this.items[this.index]);
          }
          this.progress = 0;
          this._scheduleFrame();
          return;
        }

        const commit = this.progress > 0.22 || Math.abs(this.velocity) > 0.45;
        this.animating = true;
        this.animStart = performance.now();
        this.animFrom = this.progress;
        this.animTo = commit ? 1 : 0;
        this._scheduleFrame();
      };

      this.el.addEventListener("pointerup", endDrag);
      this.el.addEventListener("pointercancel", endDrag);
    }
  };

  LiquidDrag.prototype._scheduleFrame = function () {
    if (this.rafId !== null) return;
    this.rafId = requestAnimationFrame((t) => this._render(t));
  };

  LiquidDrag.prototype._render = function (now) {
    this.rafId = null;
    if (!this.lastTime) this.lastTime = now;
    const dt = Math.min(0.05, (now - this.lastTime) / 1000);
    this.lastTime = now;

    // Smooth pointer intensity fade
    this.pointerActive += (this.pointerTarget - this.pointerActive) * Math.min(1, dt * 8);
    if (!this.dragging) {
      this.velocity *= Math.pow(0.08, dt);
    }

    if (this.animating) {
      const durMs = Math.max(200, (this.opts.duration || 0.85) * 1000 * (this.animTo === 0 ? 0.55 : 0.82));
      const t = Math.min(1, (now - this.animStart) / durMs);
      const eased = 1 - Math.pow(1 - t, 3);
      this.progress = this.animFrom + (this.animTo - this.animFrom) * eased;
      if (t >= 1) {
        this.animating = false;
        if (this.animTo === 1) {
          this.index = this.targetIndex;
          this._emitChange();
        }
        this.progress = 0;
        this.velocity = 0;
      }
    }

    if (this.useWebGL) {
      const gl = this.gl;
      const itemA = this.items[this.index];
      const itemB = this.items[this.targetIndex];
      const bgA = hexToRgb(itemA.background || "#191918");
      const bgB = hexToRgb(itemB.background || "#191918");

      gl.useProgram(this.program);
      gl.activeTexture(gl.TEXTURE0);
      gl.bindTexture(gl.TEXTURE_2D, this.textures[this.index]);
      gl.uniform1i(this.u.uTexA, 0);

      gl.activeTexture(gl.TEXTURE1);
      gl.bindTexture(gl.TEXTURE_2D, this.textures[this.targetIndex]);
      gl.uniform1i(this.u.uTexB, 1);

      gl.uniform2f(this.u.uRes, this.canvas.width, this.canvas.height);
      gl.uniform2f(this.u.uSizeA, this.sizes[this.index][0], this.sizes[this.index][1]);
      gl.uniform2f(this.u.uSizeB, this.sizes[this.targetIndex][0], this.sizes[this.targetIndex][1]);
      gl.uniform3f(this.u.uBgA, bgA[0], bgA[1], bgA[2]);
      gl.uniform3f(this.u.uBgB, bgB[0], bgB[1], bgB[2]);
      gl.uniform1f(this.u.uProgress, this.progress);
      gl.uniform1f(this.u.uDir, this.dir);
      gl.uniform1f(this.u.uVelocity, this.velocity);
      gl.uniform1f(this.u.uDistortion, this.opts.distortion);
      gl.uniform1f(this.u.uDispersion, this.opts.dispersion);
      gl.uniform1f(this.u.uShine, this.opts.shine);
      gl.uniform1f(this.u.uImageSize, this.opts.imageSize || 0.94);
      gl.uniform1f(this.u.uRotate, this.opts.rotateImages ? 1.0 : 0.0);
      gl.uniform1f(this.u.uTime, now * 0.001);
      gl.uniform2f(this.u.uPointer, this.pointerX, this.pointerY);
      gl.uniform1f(this.u.uPointerActive, this.pointerActive);

      gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
    }

    const keepRunning =
      this.dragging ||
      this.animating ||
      Math.abs(this.velocity) > 0.01 ||
      Math.abs(this.pointerTarget - this.pointerActive) > 0.01;
    if (keepRunning) {
      this._scheduleFrame();
    }
  };

  global.LiquidDrag = LiquidDrag;
})(window);
