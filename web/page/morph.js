// A card that grows into a screen from where it sits, and shrinks back into its place. The motion of Canadian AI's
// "card to screen" reference (brand.canadian-ai.ca/r/cai-ref-card-to-screen.json), without React: one surface whose place
// and size run from the card to the room, on a spring that can be caught or turned round at any moment. index.html's styles read
// `--p`: 0 is the card, 1 the screen.
const LEAVE = 0.35, still = matchMedia('(prefers-reduced-motion: reduce)'), clamp = (v) => Math.min(1, Math.max(0, v));

/** `panel` holds a `.sheet`, laid out at full size. `card` and `room` give {x, y, w, h}, both on the window. `cut` closes it at once.
 *  `grip` can be dragged down to close it. `turned(open)` runs as it starts to open or close, `rested(open)` when it stops. */
export const cardToScreen = ({panel, grip, card, room, turned, rested}) => {
  const sheet = panel.querySelector(':scope > .sheet');
  let p = 0, v = 0, open = false, raf = 0, last = 0, a, b, drag = null;
  const paint = () => {
    const at = (k) => a[k] + (b[k] - a[k]) * p, w = Math.max(1, at('w'));
    Object.assign(panel.style, {left: `${at('x')}px`, top: `${at('y')}px`, width: `${w}px`, height: `${Math.max(1, at('h'))}px`}); panel.style.setProperty('--p', clamp(p));
    Object.assign(sheet.style, {width: `${b.w}px`, height: `${b.h}px`, scale: p === 1 ? 'none' : String(w / b.w)});
    document.documentElement.style.setProperty(`--${panel.id}`, clamp(p));
  };
  const measure = () => { a = card(); b = room(); };
  const rest = () => { cancelAnimationFrame(raf); raf = 0; p = open ? 1 : 0; v = 0; paint(); if (!open) panel.hidden = true; rested?.(open); };
  const step = (now) => {
    let dt = Math.min(0.064, (now - last) / 1000); last = now;
    const to = open ? 1 : 0, w = (2 * Math.PI) / (open ? 0.34 : 0.32), z = open ? 0.86 : 1;
    for (; dt > 0; dt -= 0.004) { const h = Math.min(dt, 0.004); v += (w * w * (to - p) - 2 * z * w * v) * h; p += v * h; }
    if (Math.abs(to - p) < 0.001 && Math.abs(v) < 0.02) return rest();
    paint(); raf = requestAnimationFrame(step);
  };
  const go = () => { cancelAnimationFrame(raf); if (still.matches) return rest(); last = performance.now(); raf = requestAnimationFrame(step); };
  const turn = (to) => { if (open === to) return; open = to; measure(); if (to) panel.hidden = false; paint(); turned?.(to); go(); };
  const me = {get open() { return open; }, show: () => turn(true), hide: () => turn(false), cut: () => { if (!open) return; open = false; drag = null; measure(); turned?.(false); rest(); }, fit: () => { if (!panel.hidden && !raf && !drag) { measure(); paint(); } }};

  grip?.addEventListener('pointerdown', (e) => { if (!open || e.button || e.target.closest('button')) return; drag = {y: e.clientY, at: e.timeStamp, from: p, vy: 0, moved: false}; cancelAnimationFrame(raf); raf = 0; grip.setPointerCapture(e.pointerId); });
  grip?.addEventListener('pointermove', (e) => {
    if (!drag) return;
    const dy = e.clientY - drag.y, was = p; if (Math.abs(dy) > 4) drag.moved = true;
    p = drag.from - Math.max(dy, dy * 0.15) / (b.h * 0.9); drag.vy = (p - was) / Math.max(0.004, (e.timeStamp - drag.at) / 1000); drag.at = e.timeStamp; paint();
  });
  const drop = (e) => { if (!drag) return; const {vy, moved} = drag; drag = null; v = moved ? Math.max(-12, Math.min(12, vy)) : 0; if (e.type === 'pointerup' && moved && (vy < -1.6 || p < 1 - LEAVE)) turn(false); else go(); };
  grip?.addEventListener('pointerup', drop); grip?.addEventListener('pointercancel', drop);
  addEventListener('resize', me.fit);
  return me;
};
