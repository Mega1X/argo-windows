import ArgoCore
import Foundation

/// Page Lens, the Mac's View ▸ Page Lens (ChromiumPageLens with ArgoCore PageLensGeometry): a capsule over the page
/// that magnifies what is under it, moved by dragging or the arrow keys and closed with Escape. Windows draws it as a
/// small page of Argo's own over the tab, fed the engine's own screenshot of the area under it. It reads nothing of the
/// page but its viewport, and declines pages with a password field, a focused field or a plug-in, as the Mac does.
public enum PageLens {
    /// Pages it opens on: a website's, never in an incognito or Stronghold window.
    public static func allows(url: String, isPrivate: Bool) -> Bool {
        guard !isPrivate, let scheme = URL(string: url)?.scheme?.lowercased() else { return false }
        return scheme == "http" || scheme == "https"
    }

    /// The lens around `center`, kept inside the page (`width` × `height`, the tab's points).
    public static func lens(center: CGPoint, width: Double, height: Double) -> CGRect {
        PageLensGeometry.lens(at: center, in: CGRect(x: 0, y: 0, width: width, height: height))
    }

    /// Where the lens goes after an arrow key: 12 points, 48 with Shift, as the Mac's.
    public static func moved(_ lens: CGRect, key: String, shift: Bool, width: Double, height: Double) -> CGRect? {
        let d: CGFloat = shift ? 48 : 12
        var c = CGPoint(x: lens.midX, y: lens.midY)
        switch key {
        case "ArrowLeft": c.x -= d
        case "ArrowRight": c.x += d
        case "ArrowUp": c.y -= d
        case "ArrowDown": c.y += d
        default: return nil
        }
        return self.lens(center: c, width: width, height: height)
    }

    /// The sample around `lens` and the screenshot's clip for it, from the metrics script's answer
    /// ([pageLeft, pageTop, width, height, devicePixelRatio]); nil when the page can't be sampled.
    public static func capture(lens: CGRect, width: Double, height: Double, metrics: [Double], backingScale: Double)
        -> (sample: CGRect, clip: [String: CGFloat])? {
        guard metrics.count == 5 else { return nil }
        let page = CGRect(x: 0, y: 0, width: width, height: height)
        let sample = PageLensGeometry.sample(for: lens, in: page)
        guard let clip = PageLensGeometry.clip(sample: sample, page: page.size,
                                               cssViewport: CGRect(x: metrics[0], y: metrics[1], width: metrics[2], height: metrics[3]),
                                               deviceScale: metrics[4], backingScale: backingScale) else { return nil }
        return (sample, clip)
    }

    /// The Mac's metrics script, for Argo's own isolated world: null on a page it declines.
    public static let metricsScript = """
        (() => {
          function safe(doc, depth) {
            if (!doc || depth > 8 || doc.querySelector('input[type="password" i],input[autocomplete~="new-password" i],input[autocomplete~="current-password" i],object,embed')) return false;
            const active = doc.activeElement;
            if (active && (active.matches('input,textarea,select') || active.isContentEditable)) return false;
            for (const frame of doc.querySelectorAll('iframe,frame')) {
              if (!safe(frame.contentDocument, depth + 1)) return false;
            }
            return true;
          }
          if (!safe(document, 0)) return null;
          const v = window.visualViewport;
          return v ? [v.pageLeft,v.pageTop,v.width,v.height,window.devicePixelRatio] : null;
        })()
        """

    /// The lens's own page (lens size `width` × `height`): a capsule with a close button, the page's sample at its
    /// own size around it (so its corners match the page under them) and magnified inside it. Its script reports
    /// drags, keys and the close button as console lines starting with `mark`, and takes each new picture through
    /// argoLens(png, sx, sy, sw, sh, lx, ly).
    public static func page(width: Int, height: Int, mark: String) -> String {
        let zoom = PageLensGeometry.magnification
        let radius = height / 2
        let safeMark = mark.filter { $0.isLetter || $0.isNumber }
        return """
            <!doctype html><html><head><meta charset="utf-8"><title>Page Lens</title><style>
            html,body{margin:0;width:\(width)px;height:\(height)px;overflow:hidden;background:transparent;cursor:grab;user-select:none}
            body.drag{cursor:grabbing}
            #flat,#big{position:absolute;left:0;top:0;pointer-events:none}
            #cap{position:absolute;inset:0;border-radius:\(radius)px;overflow:hidden;box-shadow:inset 0 0 0 2px rgba(0,0,0,.46),inset 0 0 0 3px rgba(255,255,255,.86)}
            #cap.wait{background:rgba(255,255,255,.35)}
            #x{position:absolute;right:22px;top:7px;width:22px;height:22px;border-radius:11px;border:0;padding:0;
               background:rgba(255,255,255,.9);color:#111827;font:12px 'Segoe Fluent Icons','Segoe MDL2 Assets';cursor:default;
               box-shadow:0 0 0 1px rgba(0,0,0,.18)}
            #x:focus-visible{outline:2px solid #1F4E79}
            </style></head><body role="group" aria-label="Page Lens" title="Drag to move. Arrow keys move the lens. Escape closes it.">
            <img id="flat" alt=""><div id="cap" class="wait"><img id="big" alt=""></div>
            <button id="x" aria-label="Close Page Lens" title="Close Page Lens (Esc)">&#xE711;</button>
            <script>
            const M = '\(safeMark)', Z = \(zoom), W = \(width), H = \(height);
            const say = t => console.log(M + ' ' + t);
            const flat = document.getElementById('flat'), big = document.getElementById('big'), cap = document.getElementById('cap');
            window.argoLens = (png, sx, sy, sw, sh, lx, ly) => {
              const src = 'data:image/png;base64,' + png;
              flat.onload = () => {
                flat.style.cssText = `left:${sx - lx}px;top:${sy - ly}px;width:${sw}px;height:${sh}px`;
                big.style.cssText = `left:${W / 2 + (sx - lx - W / 2) * Z}px;top:${H / 2 + (sy - ly - H / 2) * Z}px;width:${sw * Z}px;height:${sh * Z}px`;
                big.src = src;
                cap.classList.remove('wait');
                say('drawn');
              };
              flat.src = src;
            };
            let drag = null;
            document.addEventListener('pointerdown', e => {
              if (e.target.id === 'x') return;
              drag = [e.screenX, e.screenY];
              document.body.setPointerCapture(e.pointerId);
              document.body.classList.add('drag');
            });
            document.addEventListener('pointermove', e => {
              if (!drag) return;
              const dx = e.screenX - drag[0], dy = e.screenY - drag[1];
              if (!dx && !dy) return;
              drag = [e.screenX, e.screenY];
              say('move ' + dx / devicePixelRatio + ' ' + dy / devicePixelRatio);
            });
            const stop = () => { drag = null; document.body.classList.remove('drag'); };
            document.addEventListener('pointerup', stop);
            document.addEventListener('pointercancel', stop);
            document.getElementById('x').addEventListener('click', () => say('close'));
            document.addEventListener('keydown', e => {
              if (e.key === 'Escape') { e.preventDefault(); say('close'); return; }
              if (e.key.startsWith('Arrow')) { e.preventDefault(); say('key ' + e.key + (e.shiftKey ? ' shift' : '')); }
            });
            </script></body></html>
            """
    }

    static func rect(_ r: CGRect) -> String {
        [r.minX, r.minY, r.width, r.height].map { String(format: "%.2f", Double($0)) }.joined(separator: "\t")
    }
}

/// Page Lens (ABI 78): 1 when it opens on `url` (0 in a private window).
@_cdecl("argo_core_page_lens_allows")
public func argo_core_page_lens_allows(_ url: UnsafePointer<CChar>?, _ isPrivate: Int32) -> Int32 {
    PageLens.allows(url: string(url), isPrivate: isPrivate != 0) ? 1 : 0
}

/// Page Lens (ABI 78): the lens around (`x`, `y`) in a `width` × `height` page, "x\ty\tw\th".
@_cdecl("argo_core_page_lens_place")
public func argo_core_page_lens_place(_ x: Double, _ y: Double, _ width: Double, _ height: Double) -> UnsafeMutablePointer<CChar> {
    returned(PageLens.rect(PageLens.lens(center: CGPoint(x: x, y: y), width: width, height: height)))
}

/// Page Lens (ABI 78): the lens `lens` ("x\ty\tw\th") moved by arrow `key`, "" for another key.
@_cdecl("argo_core_page_lens_key")
public func argo_core_page_lens_key(_ lens: UnsafePointer<CChar>?, _ key: UnsafePointer<CChar>?, _ shift: Int32,
                                    _ width: Double, _ height: Double) -> UnsafeMutablePointer<CChar> {
    let f = string(lens).split(separator: "\t").compactMap { Double($0) }
    guard f.count == 4,
          let moved = PageLens.moved(CGRect(x: f[0], y: f[1], width: f[2], height: f[3]), key: string(key), shift: shift != 0,
                                     width: width, height: height) else { return returned("") }
    return returned(PageLens.rect(moved))
}

/// Page Lens (ABI 78): for `lens` and the metrics script's answer `metrics` (JSON array), the sample's rect and the
/// screenshot's clip, "sx\tsy\tsw\tsh\tx\ty\twidth\theight\tscale"; "" when the page can't be sampled.
@_cdecl("argo_core_page_lens_capture")
public func argo_core_page_lens_capture(_ lens: UnsafePointer<CChar>?, _ width: Double, _ height: Double,
                                        _ metrics: UnsafePointer<CChar>?, _ backingScale: Double) -> UnsafeMutablePointer<CChar> {
    let f = string(lens).split(separator: "\t").compactMap { Double($0) }
    let m = ((try? JSONSerialization.jsonObject(with: Data(string(metrics).utf8))) as? [Any])?
        .compactMap { ($0 as? NSNumber)?.doubleValue } ?? []
    guard f.count == 4,
          let (sample, clip) = PageLens.capture(lens: CGRect(x: f[0], y: f[1], width: f[2], height: f[3]), width: width,
                                                height: height, metrics: m, backingScale: backingScale),
          let x = clip["x"], let y = clip["y"], let w = clip["width"], let h = clip["height"], let s = clip["scale"]
    else { return returned("") }
    let numbers = [x, y, w, h, s].map { String(format: "%.4f", Double($0)) }.joined(separator: "\t")
    return returned(PageLens.rect(sample) + "\t" + numbers)
}

/// Page Lens (ABI 78): the metrics script, for Argo's isolated world.
@_cdecl("argo_core_page_lens_metrics_script")
public func argo_core_page_lens_metrics_script() -> UnsafeMutablePointer<CChar> {
    returned(PageLens.metricsScript)
}

/// Page Lens (ABI 78): the lens's own page for a `width` × `height` lens; its console lines start with `mark`.
@_cdecl("argo_core_page_lens_page")
public func argo_core_page_lens_page(_ width: Int32, _ height: Int32, _ mark: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(PageLens.page(width: Int(width), height: Int(height), mark: string(mark)))
}
