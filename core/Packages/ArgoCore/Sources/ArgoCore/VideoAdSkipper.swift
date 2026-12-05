import Foundation

/// Video ads on YouTube, handled from Argo's isolated world, never the page's (CLAUDE.md): when the player shows an
/// ad, it is muted, run to its end and skipped, and the ad slots around the video are hidden. It reads only the
/// player's own state (whether an ad shows) and touches only the video element and the skip button. Applied as a
/// page of YouTube commits, while ad blocking is on and not paused for the site.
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
          let restore = null;
          function tick() {
            const player = document.querySelector('.html5-video-player');
            const video = player && player.querySelector('video');
            if (!video) return;
            const ad = player.classList.contains('ad-showing') || player.classList.contains('ad-interrupting');
            if (ad) {
              if (!restore) restore = { muted: video.muted, rate: video.playbackRate };
              video.muted = true;
              if (isFinite(video.duration) && video.duration > 0) video.currentTime = Math.max(0, video.duration - 0.1);
              else video.playbackRate = 16;
              for (const b of player.querySelectorAll('.ytp-ad-skip-button, .ytp-ad-skip-button-modern, .ytp-skip-ad-button')) b.click();
            } else if (restore) {
              video.muted = restore.muted;
              video.playbackRate = restore.rate;
              restore = null;
            }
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
          new MutationObserver(find).observe(document.documentElement, { childList: true, subtree: true });
          find();
        })();
        """
    }
}
