import ArgoCore
import Foundation

/// Sleeping tabs, the Mac's Settings ▸ Tabs ▸ Memory: which hidden pages the minute's pass asks to close
/// (TabSleepPolicy), what each page is asked first, and what keeps one awake.
///
/// The Mac's engine discards a page in place. CEF can't, so on Windows the page closes and its tab stays; it loads
/// again when it's shown, with the address, the scroll position and what Back leads to kept by the window.
public enum TabSleep {
    /// A page as the window sees it.
    public struct Page: Equatable, Sendable {
        /// Seconds since it left the screen; nil while it shows.
        public var hidden: TimeInterval?
        public var url: String
        /// "loading", "capturing", "devTools", "split" (a pane of a Split View) and "peek" keep it awake; "waiting": it refused
        /// lately.
        public var flags: Set<String>

        public init(hidden: TimeInterval?, url: String, flags: Set<String> = []) {
            self.hidden = hidden
            self.url = url
            self.flags = flags
        }
    }

    public struct Asked: Equatable, Sendable {
        public var index: Int
        public var reason: TabSleepPolicy.Reason
    }

    /// The pages this pass asks, and whether it swept because Windows runs short of memory. `sinceSweep`: seconds since
    /// the last such sweep, nil for none. `memoryLoad`: Windows' percentage in use, read as Lookout reads it.
    /// `testAfter`: the website check's shorter time, which protects no recent tab.
    public static func pass(_ pages: [Page], settings: AppSettings, memoryLoad: Int, sinceSweep: TimeInterval?,
                            testAfter: TimeInterval? = nil, now: Date = Date()) -> (asked: [Asked], swept: Bool) {
        let ids = pages.map { _ in UUID() }
        let index = Dictionary(uniqueKeysWithValues: ids.enumerated().map { ($1, $0) })
        let policyPages = zip(ids, pages).map { id, p in
            TabSleepPolicy.Page(id: id, hiddenAt: p.hidden.map { now.addingTimeInterval(-$0) }, keptActive: settings.keepsActive(url: p.url))
        }
        let visible = zip(ids, pages).filter { $1.hidden == nil }.map(\.0)
        var asked: [Asked] = []
        func run(_ policy: TabSleepPolicy) {
            let cutoff = now.addingTimeInterval(-policy.hiddenFor)
            var count = 0
            for id in policy.candidates(policyPages, visible: visible, now: now) {
                guard let n = index[id], !asked.contains(where: { $0.index == n }) else { continue }
                let p = pages[n]
                guard hold(p, hiddenAt: policyPages[n].hiddenAt, before: cutoff) == nil, !p.flags.contains("waiting") else { continue }
                if let limit = policy.limit, count >= limit { break }
                count += 1
                asked.append(Asked(index: n, reason: policy.reason))
            }
        }
        if let testAfter {
            run(TabSleepPolicy(hiddenFor: testAfter, keepsRecentTabs: false))
        } else if settings.tabSleepTimerEnabled {
            run(.timer(settings.tabSleepAfter))
        }
        let pressure: PerfSystemSample.Pressure
        switch LookoutLinks.PC(memoryLoad: memoryLoad).memory {
        case .critical: pressure = .critical
        case .warning: pressure = .warning
        default: pressure = .normal
        }
        let swept = TabSleepPolicy.sweepsForPressure(pressure, enabled: settings.tabSleepOnMemoryPressure,
                                                     lastSweep: sinceSweep.map { now.addingTimeInterval(-$0) }, now: now)
        if swept { run(.memoryPressure(pressure)) }
        return (asked, swept)
    }

    static func hold(_ p: Page, hiddenAt: Date?, before cutoff: Date) -> String? {
        // A split shows whole: a pane alone never sleeps.
        if p.flags.contains("split") { return "split" }
        // A Peek waits over its tab, and closes into it.
        if p.flags.contains("peek") { return "peek" }
        // Argo's own pages keep what they show in the page itself.
        guard p.url.hasPrefix("http://") || p.url.hasPrefix("https://") else { return "ownPage" }
        return TabSleepPolicy.hold(.init(hiddenAt: hiddenAt, visible: p.hidden == nil, loading: p.flags.contains("loading"),
                                         capturing: p.flags.contains("capturing"), devTools: p.flags.contains("devTools")),
                                   before: cutoff)?.rawValue
    }

    /// Each frame of a page is asked with this; its answer goes to the console after `mark`:
    /// "<mark><frame>\t<why it stays awake, or empty>\t<how far it is scrolled>". The Mac's checks: sound, Picture in
    /// Picture, text the user typed (a field that differs from what the page gave it, or anything in an editor) and
    /// the page's own onbeforeunload.
    public static func probe(mark: String, frame: Int) -> String {
        """
        (() => {
          let why = '';
          const say = (reason) => { why = why || reason; };
          const fields = new Set(['text', 'search', 'email', 'url', 'tel', 'number', 'password', 'date', 'time', 'datetime-local', 'month', 'week', 'file', 'textarea']);
          const visit = (root) => {
            for (const el of root.querySelectorAll('*')) {
              if (el instanceof HTMLMediaElement) {
                if (!el.paused && !el.ended && !el.muted && el.volume > 0) say('audible');
              } else if (el instanceof HTMLInputElement || el instanceof HTMLTextAreaElement) {
                if (fields.has(el.type) && !el.disabled && !el.readOnly && el.value && el.value !== el.defaultValue) say('typed');
              } else if (el.isContentEditable && !(el.parentElement && el.parentElement.isContentEditable) && el.textContent.trim()) {
                say('typed');
              }
              if (el.shadowRoot) visit(el.shadowRoot);
            }
          };
          try {
            visit(document);
            if (document.designMode === 'on') say('typed');
            if (document.pictureInPictureElement || (window.documentPictureInPicture && window.documentPictureInPicture.window)) say('pictureInPicture');
            if (typeof window.onbeforeunload === 'function') say('beforeunload');
          } catch (e) { say('no reply'); }
          console.log('\(mark)\(frame)\\t' + why + '\\t' + Math.round(window.scrollY || 0));
        })()
        """
    }

    /// Chromium's count of open calls in the page's process (Performance.getMetrics' answer), which the page's own
    /// world can't show: "call" while there is one, "no reply" for an answer that doesn't say.
    public static func refusal(metrics json: String) -> String {
        guard let object = try? JSONSerialization.jsonObject(with: Data(json.utf8)) as? [String: Any],
              let metrics = object["metrics"] as? [[String: Any]],
              let calls = metrics.first(where: { $0["name"] as? String == "RTCPeerConnections" })?["value"] as? NSNumber else {
            return "no reply"
        }
        return calls.doubleValue > 0 ? "call" : ""
    }

    /// Lines of "seconds hidden (-1 while it shows)\tflags joined by ,\taddress".
    static func pages(_ text: String) -> [Page] {
        text.split(separator: "\n").map { line in
            let parts = line.split(separator: "\t", maxSplits: 2, omittingEmptySubsequences: false).map(String.init)
            let hidden = parts.first.flatMap(Double.init).flatMap { $0 < 0 ? nil : $0 }
            return Page(hidden: hidden, url: parts.count > 2 ? parts[2] : "",
                        flags: Set(parts.count > 1 ? parts[1].split(separator: ",").map(String.init) : []))
        }
    }
}

/// One pass (ABI 88): "1" on the first line when it swept for memory, then "index\treason" for each page to ask.
/// `sinceSweep` and `testAfter` are seconds, below 0 for none.
@_cdecl("argo_core_tab_sleep")
public func argo_core_tab_sleep(_ settings: UnsafePointer<CChar>?, _ pages: UnsafePointer<CChar>?, _ memoryLoad: Int32,
                                _ sinceSweep: Double, _ testAfter: Double) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(settings.map { String(cString: $0) }).settings
    let pass = TabSleep.pass(TabSleep.pages(string(pages)), settings: s, memoryLoad: Int(memoryLoad),
                             sinceSweep: sinceSweep < 0 ? nil : sinceSweep, testAfter: testAfter < 0 ? nil : testAfter)
    return returned(([pass.swept ? "1" : "0"] + pass.asked.map { "\($0.index)\t\($0.reason.rawValue)" }).joined(separator: "\n"))
}

/// 1 when settings.json keeps the site at `url` active (Keep This Site Active).
@_cdecl("argo_core_keeps_active")
public func argo_core_keeps_active(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?) -> Int32 {
    settingsLoaded(settings.map { String(cString: $0) }).settings.keepsActive(url: string(url)) ? 1 : 0
}

@_cdecl("argo_core_tab_sleep_probe")
public func argo_core_tab_sleep_probe(_ mark: UnsafePointer<CChar>?, _ frame: Int32) -> UnsafeMutablePointer<CChar> {
    returned(TabSleep.probe(mark: string(mark), frame: Int(frame)))
}

@_cdecl("argo_core_tab_sleep_refusal")
public func argo_core_tab_sleep_refusal(_ metrics: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(TabSleep.refusal(metrics: string(metrics)))
}
