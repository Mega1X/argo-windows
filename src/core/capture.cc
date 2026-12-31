#include "core/capture.h"

#include <algorithm>
#include <cstdio>

namespace argo::core {

std::string FullPageCaptureParams(double width, double height) {
  char params[200];
  std::snprintf(params, sizeof(params),
                "{\"format\":\"png\",\"captureBeyondViewport\":true,\"clip\":{\"x\":0,\"y\":0,\"width\":%g,"
                "\"height\":%g,\"scale\":1}}",
                (std::max)(1.0, width), (std::min)((std::max)(1.0, height), kCaptureMaxHeight));
  return params;
}

std::string AreaCaptureParams(double x, double y, double width, double height) {
  char params[200];
  std::snprintf(params, sizeof(params),
                "{\"format\":\"png\",\"clip\":{\"x\":%.2f,\"y\":%.2f,\"width\":%.2f,\"height\":%.2f,\"scale\":1}}",
                x, y, (std::max)(1.0, width), (std::max)(1.0, height));
  return params;
}

// The part a click takes is chosen as the Mac chooses it (ContentCapture.arcScore): pictures first, and nothing small,
// inline or as big as the window. Styles go through the CSSOM: a page's Content Security Policy binds Argo's world too.
const char kCaptureAreaScript[] = R"JS((() => new Promise(done => {
  const make = (style, parent) => {
    const el = document.createElement('div');
    for (const [k, v] of Object.entries({all: 'initial', position: 'fixed', 'box-sizing': 'border-box', ...style}))
      el.style.setProperty(k, v, 'important');
    parent.appendChild(el);
    return el;
  };
  const cover = make({inset: '0', width: '100%', height: '100%', margin: '0', border: '0', padding: '0', background: 'transparent',
                      cursor: 'crosshair', overflow: 'hidden', 'z-index': '2147483647', 'touch-action': 'none'},
                     // What is outside an open dialog hears no clicks.
                     [...document.querySelectorAll('dialog:modal')].pop() || document.documentElement);
  try { cover.popover = 'manual'; cover.showPopover(); } catch {}
  const lens = make({left: '0', top: '0', width: '0', height: '0', 'border-radius': '6px', 'pointer-events': 'none',
                     'box-shadow': '0 0 0 100vmax rgba(17,24,39,.35)'}, cover);
  const hint = make({left: '50%', bottom: '24px', transform: 'translateX(-50%)', padding: '8px 14px', 'border-radius': '10px',
                     background: '#111827', color: '#fff', font: '13px "Segoe UI",sans-serif', 'white-space': 'nowrap',
                     'pointer-events': 'none'}, cover);
  hint.textContent = 'Click a part of the page, or drag around it. Esc cancels.';
  let from = null, area = null, dragged = false;
  const show = r => {
    area = r;
    const s = (k, v) => lens.style.setProperty(k, v, 'important');
    s('left', (r ? r.x : 0) + 'px'); s('top', (r ? r.y : 0) + 'px');
    s('width', (r ? r.width : 0) + 'px'); s('height', (r ? r.height : 0) + 'px');
    s('outline', r ? '3px solid #1F4E79' : 'none');
  };
  const inside = (x1, y1, x2, y2) => {
    const x = Math.max(0, Math.min(x1, x2)), y = Math.max(0, Math.min(y1, y2));
    return {x, y, width: Math.min(innerWidth, Math.max(x1, x2)) - x, height: Math.min(innerHeight, Math.max(y1, y2)) - y};
  };
  const score = e => {
    const r = e.getBoundingClientRect();
    let s = (r.width + r.height) / 1000;
    if (Math.min(r.width, r.height) < 100) s -= 5;
    if (r.width >= innerWidth) s -= 5;
    if (r.height >= innerHeight) s -= 5;
    if (r.width * r.height > innerWidth * innerHeight * .7) s -= 5;
    if (['IMG', 'PICTURE', 'OBJECT'].includes(e.tagName)) s += 5;
    return getComputedStyle(e).display === 'inline' ? s - 10 : s;
  };
  const under = (x, y) => {
    let best = null, most = 0;
    for (const e of document.elementsFromPoint(x, y)) {
      if (cover.contains(e)) continue;
      const s = score(e);
      if (s >= 0 && (!best || s > most)) { best = e; most = s; }
    }
    if (!best) return null;
    const r = best.getBoundingClientRect(), part = inside(r.left, r.top, r.right, r.bottom);
    return part.width >= 8 && part.height >= 8 ? part : null;
  };
  const end = r => {
    if (!done) return;
    const answer = done;
    done = null;
    removeEventListener('keydown', key, true);
    document.removeEventListener('visibilitychange', hidden);
    clearInterval(watch);
    cover.remove();
    if (!r) return answer(null);
    const at = {x: r.x + scrollX, y: r.y + scrollY, width: r.width, height: r.height};
    // Two frames on, the page is painted without the cover.
    requestAnimationFrame(() => requestAnimationFrame(() => answer(at)));
  };
  const key = e => {
    if (e.key !== 'Escape') return;
    e.preventDefault(); e.stopImmediatePropagation();
    end(null);
  };
  const hidden = () => end(null);
  const on = (type, act) => cover.addEventListener(type, e => { e.preventDefault(); e.stopPropagation(); act(e); });
  on('pointerdown', e => {
    if (e.button) return;
    from = {x: e.clientX, y: e.clientY}; dragged = false;
    try { cover.setPointerCapture(e.pointerId); } catch {}
  });
  on('pointermove', e => {
    if (from && (dragged = dragged || Math.hypot(e.clientX - from.x, e.clientY - from.y) >= 4))
      show(inside(from.x, from.y, e.clientX, e.clientY));
    else if (!from) show(under(e.clientX, e.clientY));
  });
  on('pointerup', e => {
    if (e.button || !from) return;
    const r = dragged ? inside(from.x, from.y, e.clientX, e.clientY) : under(e.clientX, e.clientY);
    from = null; dragged = false;
    if (r && r.width >= 8 && r.height >= 8) end(r); else show(null);
  });
  on('click', () => {});
  on('contextmenu', () => end(null));
  addEventListener('keydown', key, true);
  document.addEventListener('visibilitychange', hidden);
  // A page that takes the cover away with its own changes calls it off.
  const watch = setInterval(() => { if (!cover.isConnected) end(null); }, 500);
  show(null);
}))())JS";

std::vector<std::uint8_t> DibFromBgra(int width, int height, const std::vector<std::uint8_t>& bgra) {
  if (width <= 0 || height <= 0) return {};
  const size_t row = static_cast<size_t>(width) * 4;
  if (bgra.size() < row * static_cast<size_t>(height)) return {};
  std::vector<std::uint8_t> dib(40 + row * static_cast<size_t>(height), 0);
  auto put32 = [&](size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) dib[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
  };
  put32(0, 40);                                  // biSize
  put32(4, static_cast<std::uint32_t>(width));   // biWidth
  put32(8, static_cast<std::uint32_t>(height));  // biHeight: positive, rows bottom-up
  dib[12] = 1;                                   // biPlanes
  dib[14] = 32;                                  // biBitCount
  put32(20, static_cast<std::uint32_t>(row * height));  // biSizeImage; biCompression BI_RGB (0)
  for (int y = 0; y < height; ++y) {
    std::copy_n(bgra.begin() + static_cast<std::ptrdiff_t>(row * y), row,
                dib.begin() + 40 + static_cast<std::ptrdiff_t>(row * (height - 1 - y)));
  }
  return dib;
}

}  // namespace argo::core
