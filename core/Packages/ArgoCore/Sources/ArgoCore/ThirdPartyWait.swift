import Foundation

/// Third parties wait their turn (Settings ▸ Privacy ▸ Speed ▸ "Load the page first"): the page a person opened
/// draws before what other sites add to it.
///
/// - **Embeds** (video, maps, social posts, music players) from another site show a quiet placeholder instead.
///   Nothing is asked of the embed's owner until the person clicks it, or until the page has settled and the
///   embed is on screen or close to it. The engine holds the frame's request (`setThirdPartiesWait`); the
///   placeholder lets it go by adding `releaseKey` to its address, which the engine takes off again before the
///   request leaves.
/// - **Other sites' async scripts** run after the page's first largest paint, at most 3 s later (Chromium's
///   DelayAsyncScriptExecution, cross-site only). Payments, robot checks and sign-in never wait: `neverWaits`
///   is the list Blink holds (engine/chromium/patches/cra-third-parties-wait.patch).
///
/// Per site, the site's menu turns both off (`AppSettings.thirdPartiesWaitOffHosts`).
public enum ThirdPartyWait {
    /// What the placeholder adds to an embed's address to let it load; never sent to the network.
    public static let releaseKey = "argo-embed-go"
    /// How close to the screen, in points, an embed loads once the page has settled.
    public static let nearDistance = 600
    /// How long after the page's load event it counts as settled, in milliseconds.
    public static let settleDelay = 800

    /// Embeds that wait, as host and path without the scheme or "www.", with the name the placeholder shows.
    public static let embeds: [(prefix: String, name: String)] = [
        ("youtube.com/embed/", "YouTube"), ("youtube-nocookie.com/embed/", "YouTube"),
        ("player.vimeo.com/video/", "Vimeo"), ("dailymotion.com/embed/", "Dailymotion"),
        ("player.twitch.tv/", "Twitch"), ("clips.twitch.tv/embed", "Twitch"),
        ("platform.twitter.com/embed/", "X"), ("syndication.twitter.com/", "X"),
        ("instagram.com/p/", "Instagram"), ("instagram.com/reel/", "Instagram"),
        ("facebook.com/plugins/", "Facebook"), ("tiktok.com/embed/", "TikTok"),
        ("embed.reddit.com/", "Reddit"), ("linkedin.com/embed/", "LinkedIn"),
        ("google.com/maps/embed", "Google Maps"), ("maps.google.com/maps", "Google Maps"),
        ("open.spotify.com/embed", "Spotify"), ("w.soundcloud.com/player/", "SoundCloud"),
        ("bandcamp.com/EmbeddedPlayer/", "Bandcamp"), ("embed.music.apple.com/", "Apple Music"),
        ("embed.podcasts.apple.com/", "Apple Podcasts"), ("codepen.io/", "CodePen"),
    ]

    public static var prefixes: [String] { embeds.map { $0.prefix.lowercased() } }

    /// Scripts that never wait: payments, robot checks and sign-in, as Blink holds them.
    public static let neverWaits: [String] = [
        "stripe.com", "stripe.network", "paypal.com", "paypalobjects.com", "braintreegateway.com",
        "braintree-api.com", "adyen.com", "adyenpayments.com", "checkout.com", "squareup.com", "squarecdn.com",
        "klarna.com", "klarnaservices.com", "affirm.com", "afterpay.com", "payments-amazon.com", "pay.google.com",
        "cdn-apple.com",
        "recaptcha.net", "www.google.com", "www.gstatic.com", "hcaptcha.com", "challenges.cloudflare.com",
        "arkoselabs.com", "funcaptcha.com", "geetest.com", "friendlycaptcha.com",
        "accounts.google.com", "apple.com", "microsoftonline.com", "msauth.net", "live.com", "auth0.com",
        "okta.com", "oktacdn.com", "clerk.com", "clerk.accounts.dev", "firebaseapp.com", "accounts.dev",
    ]

    public static func neverWaits(scriptAddress: String) -> Bool {
        guard let host = URL(string: scriptAddress)?.host?.lowercased() else { return false }
        return neverWaits.contains { host == $0 || host.hasSuffix("." + $0) }
    }

    /// The embed a frame at `address` is, when it waits on a page at `page`: its name, or nil when it loads at
    /// once (not an embed Argo knows, the same site as the page, or not on the web).
    public static func heldEmbed(_ address: String, on page: String) -> String? {
        guard let url = URL(string: address), let scheme = url.scheme?.lowercased(), scheme == "http" || scheme == "https",
              var host = url.host?.lowercased(), let pageHost = URL(string: page)?.host?.lowercased(),
              SiteKey.site(ofHost: host) != SiteKey.site(ofHost: pageHost) else { return nil }
        if host.hasPrefix("www.") { host.removeFirst(4) }
        let rest = (host + url.path).lowercased()
        return embeds.first { rest.hasPrefix($0.prefix.lowercased()) }?.name
    }

    /// The placeholder, in Argo's isolated world of every frame: a quiet box in the embed's place with its name
    /// and "Click to load". It reads only frames' addresses and sizes, never the page's own data.
    public static func placeholderScript() -> String {
        let table = embeds.map { "[\(json($0.prefix.lowercased())),\(json($0.name))]" }.joined(separator: ",")
        return """
        (() => {
          if (window.__argoHold) return;
          const H = window.__argoHold = { on: true, settled: false, waiting: new Set() };
          const embeds = [\(table)];
          const site = h => h.split('.').slice(-2).join('.');
          function heldName(src) {
            try {
              const u = new URL(src, location.href);
              if (u.protocol !== 'https:' && u.protocol !== 'http:') return null;
              if (u.searchParams.has('\(releaseKey)') || site(u.hostname) === site(location.hostname)) return null;
              const rest = (u.hostname.replace(/^www\\./, '') + u.pathname).toLowerCase();
              const hit = embeds.find(e => rest.startsWith(e[0]));
              return hit ? hit[1] : null;
            } catch { return null; }
          }
          function release(f) {
            const box = f.__argoBox;
            if (!box) return;
            f.__argoBox = null;
            H.waiting.delete(f);
            seen.unobserve(box);
            const u = new URL(f.src, location.href);
            u.searchParams.set('\(releaseKey)', '1');
            box.remove();
            f.style.removeProperty('display');
            f.src = u.href;
          }
          const seen = new IntersectionObserver(entries => {
            for (const e of entries) {
              const f = e.target.__argoFrame;
              if (!f) continue;
              if (e.isIntersecting) { if (H.settled) release(f); else H.waiting.add(f); }
              else H.waiting.delete(f);
            }
          }, { rootMargin: '\(nearDistance)px' });
          function size(f) {
            const w = f.getAttribute('width'), h = f.getAttribute('height');
            const px = v => v && /^\\d+$/.test(v) ? v + 'px' : v;
            return [px(w) || f.style.width || '100%', px(h) || f.style.height || ''];
          }
          function hold(f) {
            if (f.__argoBox !== undefined || !H.on) return;
            const name = heldName(f.src);
            if (!name) { f.__argoBox = null; return; }
            const [w, h] = size(f);
            const box = document.createElement('div');
            box.__argoFrame = f;
            const root = box.attachShadow({ mode: 'closed' });
            root.innerHTML = '<style>:host{all:initial;display:block;box-sizing:border-box;cursor:pointer;' +
              'border-radius:10px;border:1px solid rgba(17,24,39,.1);background:rgba(17,24,39,.035);' +
              'font:13px -apple-system,system-ui,sans-serif;color:#111827}' +
              '@media (prefers-color-scheme:dark){:host{background:rgba(255,255,255,.05);border-color:rgba(255,255,255,.12);color:#F3F4F6}}' +
              'div{height:100%;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:4px;padding:16px}' +
              'span{opacity:.6}</style><div><b></b><span>Click to load</span></div>';
            root.querySelector('b').textContent = name;
            box.style.width = w;
            box.style.height = h || (box.style.width === '100%' ? '0' : '200px');
            if (!h && w === '100%') box.style.aspectRatio = '16 / 9';
            box.title = name;
            box.addEventListener('click', e => { e.preventDefault(); e.stopPropagation(); release(f); }, true);
            f.__argoBox = box;
            f.style.setProperty('display', 'none', 'important');
            f.before(box);
            seen.observe(box);
          }
          function scan(node) {
            if (node.tagName === 'IFRAME') hold(node);
            if (node.querySelectorAll) for (const f of node.querySelectorAll('iframe')) hold(f);
          }
          new MutationObserver(list => {
            for (const m of list) {
              if (m.type === 'attributes') { if (m.target.__argoBox === null) m.target.__argoBox = undefined; hold(m.target); }
              else for (const n of m.addedNodes) if (n.nodeType === 1) scan(n);
            }
          }).observe(document, { childList: true, subtree: true, attributes: true, attributeFilter: ['src'] });
          H.releaseAll = () => { H.on = false; for (const f of document.querySelectorAll('iframe')) release(f); };
          addEventListener('load', () => setTimeout(() => {
            H.settled = true;
            for (const f of [...H.waiting]) release(f);
          }, \(settleDelay)), { once: true });
        })();
        """
    }

    private static func json(_ s: String) -> String {
        String(data: (try? JSONSerialization.data(withJSONObject: [s], options: .withoutEscapingSlashes)) ?? Data("[\"\"]".utf8), encoding: .utf8)
            .map { String($0.dropFirst().dropLast()) } ?? "\"\""
    }
}
