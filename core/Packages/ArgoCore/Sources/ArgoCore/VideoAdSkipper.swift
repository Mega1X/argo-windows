import Foundation

/// Video ads on YouTube, handled from Argo's isolated world, never the page's (CLAUDE.md): when the player shows an
/// ad, it is muted, run to its end and skipped, and the ad slots around the video are hidden. It reads only the
/// player's own state (whether an ad shows) and touches only the video element and the skip button. Applied as a
/// page of YouTube commits, while ad blocking is on and not paused for the site.
///
/// An ad can end on a card that stays until its Skip button is pressed, and the player takes only a real press. The app
/// gives one when the script asks for it: a console line with the secret `argoSkipMark` the app set in Argo's world,
/// then the button's middle. Until that press is over, one that would land on anything else is kept from the page.
public enum VideoAdSkipper {
    public static let hosts = ["youtube.com", "youtube-nocookie.com"]

    public static func applies(to address: String) -> Bool {
        guard let url = URL(string: address), url.scheme == "https", let host = url.host?.lowercased() else { return false }
        return hosts.contains { host == $0 || host.hasSuffix("." + $0) }
    }

    /// Ad slots YouTube draws around the video and in its lists.
    static let hiddenSlots = [
        "#player-ads", "#masthead-ad", "ytd-ad-slot-renderer", "ytd-in-feed-ad-layout-renderer",
        "ytd-banner-promo-renderer", "ytd-statement-banner-renderer", "ytd-promoted-sparkles-web-renderer",
        "ytd-display-ad-renderer", "ytd-companion-slot-renderer", "ytd-action-companion-ad-renderer",
        ".ytd-merch-shelf-renderer", "ytm-promoted-sparkles-web-renderer", "ad-slot-renderer",
    ]

    public static func script() -> String {
        let css = hiddenSlots.joined(separator: ",") + "{display:none!important}"
        return """
        (() => {
          if (window.__argoVideoAds) return;
          window.__argoVideoAds = true;
          const sheet = new CSSStyleSheet();
          sheet.replaceSync('\(css)');
          document.adoptedStyleSheets = [...document.adoptedStyleSheets, sheet];
          const skips = '.ytp-skip-ad-button, .ytp-ad-skip-button-modern, .ytp-ad-skip-button, '
            + 'button[class*="skip-ad"], button[class*="ad-skip"], .ytp-ad-module button[class*="skip"]';
          let restore = null, timer = 0, asked = 0, tries = 0, aim = null;
          const under = b => {
            const r = b.getBoundingClientRect();
            if (r.width < 8 || r.height < 8 || getComputedStyle(b).visibility !== 'visible') return null;
            const x = Math.round(r.left + r.width / 2), y = Math.round(r.top + r.height / 2);
            const top = document.elementFromPoint(x, y);
            return top && b.contains(top) ? { b, x, y } : null;
          };
          const ready = player => {
            for (const b of player.querySelectorAll(skips)) { const at = under(b); if (at) return at; }
            return null;
          };
          for (const type of ['pointerdown', 'mousedown', 'pointerup', 'mouseup', 'click']) {
            addEventListener(type, e => {
              if (!aim || !e.isTrusted || Math.abs(e.clientX - aim.x) > 1 || Math.abs(e.clientY - aim.y) > 1) return;
              // What the person was typing in keeps the keys.
              if (type === 'mousedown') e.preventDefault();
              if (!aim.b.contains(e.target)) { e.preventDefault(); e.stopImmediatePropagation(); }
              if (type === 'click') aim = null;
            }, true);
          }
          function press(at) {
            const mark = globalThis.argoSkipMark;
            if (!mark) return at.b.click();
            const now = Date.now();
            if (now - asked < 1000 || tries >= 8) return;
            asked = now;
            tries += 1;
            aim = at;
            setTimeout(() => { if (aim === at) aim = null; }, 900);
            console.debug(mark + at.x + ',' + at.y);
          }
          function tick() {
            const player = document.querySelector('.html5-video-player');
            const video = player && player.querySelector('video');
            const ad = !!video && (player.classList.contains('ad-showing') || player.classList.contains('ad-interrupting'));
            if (ad) {
              if (!restore) restore = { muted: video.muted, rate: video.playbackRate };
              video.muted = true;
              // Not once it's there: an ad sent back from its end would play again.
              if (isFinite(video.duration) && video.duration > 0) {
                if (!video.ended && video.currentTime < video.duration - 0.5) video.currentTime = Math.max(0, video.duration - 0.1);
              } else video.playbackRate = 16;
            } else if (restore && video) {
              video.muted = restore.muted;
              video.playbackRate = restore.rate;
              restore = null;
            }
            const at = player ? ready(player) : null;
            if (at) press(at);
            else if (!ad) tries = 0;
            // The next ad of a row, and the button itself, come without the player's class changing.
            if ((ad || at) && !timer) timer = setInterval(tick, 250);
            else if (!ad && !at && timer) { clearInterval(timer); timer = 0; }
          }
          // Only the player's own class changes, once it exists; until then, nodes being added.
          let watched = null;
          const onPlayer = new MutationObserver(tick);
          const find = () => {
            const player = document.querySelector('.html5-video-player');
            if (player && player !== watched) {
              watched = player;
              onPlayer.disconnect();
              onPlayer.observe(player, { attributes: true, attributeFilter: ['class'] });
              tick();
            }
          };
          // The document itself: at its very start, when this runs, it has no root element yet.
          new MutationObserver(find).observe(document, { childList: true, subtree: true });
          find();
        })();
        """
    }
}
