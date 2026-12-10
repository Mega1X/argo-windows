import ArgoCore
import Foundation

/// Lookout on Windows (the Mac's LookoutLinks with ArgoCore's Lookout): the pointer resting on a link in the shown page
/// starts loading that page before the click, decided on this PC from what the person does in Argo and nothing else.
/// Windows sees a rest through the page's status text (the link under the pointer), so a rest is the only trigger so
/// far; a rest on a same-site link loads it only until its first script (prerender_until_script), so none of its code
/// runs before a click, with a prefetch of the same address beside it, for an engine that doesn't know that kind yet.
///
/// Everything CLAUDE.md asks of Lookout holds here: only plain http(s) GETs that name nothing state-changing and carry
/// no token (Lookout.isSafe), never in an incognito window, never on Windows' battery saver, a metered connection or
/// critically short of memory, one speculation while memory is short, at most two a page, and Settings ▸ Privacy ▸
/// "Load pages before you click" and the per-site off (lookoutOffHosts) turn it off.
public enum LookoutLinks {
    /// What Windows says about the PC now, as the Mac's power, data and memory state.
    public struct PC: Equatable, Sendable {
        public var incognito = false
        /// Windows' battery saver (energy saver), the Mac's Low Power Mode.
        public var batterySaver = false
        /// A metered connection, the Mac's Low Data Mode.
        public var metered = false
        /// Physical memory in use, as Task Manager's percentage.
        public var memoryLoad = 0

        public init(incognito: Bool = false, batterySaver: Bool = false, metered: Bool = false, memoryLoad: Int = 0) {
            self.incognito = incognito
            self.batterySaver = batterySaver
            self.metered = metered
            self.memoryLoad = memoryLoad
        }

        /// Windows has no pressure levels as macOS does: 90 % in use counts as its warning, 97 % as critical.
        public var memory: Lookout.Memory { memoryLoad >= 97 ? .critical : memoryLoad >= 90 ? .warning : .normal }
    }

    public static func conditions(_ settings: AppSettings, page: String, pc: PC) -> Lookout.Conditions {
        Lookout.Conditions(enabled: settings.lookout, siteAllowed: settings.lookoutAllowed(on: page), privateSpace: pc.incognito,
                           lowPower: pc.batterySaver, lowData: pc.metered, memory: pc.memory)
    }

    /// What a rest on `link` in `page` starts, and how many speculations the page may hold now; nil for nothing.
    public static func rest(on link: String, in page: String, settings: AppSettings, pc: PC) -> (kind: Lookout.Kind, limit: Int)? {
        let conditions = conditions(settings, page: page, pc: pc)
        guard conditions.allows, let kind = Lookout.kind(for: link, on: page, trigger: .rest, untilScript: true),
              kind != .prefetch else { return nil }
        return (kind, conditions.limit)
    }

    /// What a plain left press on `link` in `page` starts before the click lands (the Mac's LookoutLinks.press): a
    /// same-site page is prerendered fully, another site's prefetched, which Chromium does without its cookies.
    public static func press(on link: String, in page: String, settings: AppSettings, pc: PC) -> (kind: Lookout.Kind, limit: Int)? {
        let conditions = conditions(settings, page: page, pc: pc)
        guard conditions.allows, let kind = Lookout.kind(for: link, on: page, trigger: .press) else { return nil }
        return (kind, conditions.limit)
    }

    /// Lookout in the address bar (the Mac's lookoutTopRow, for a new tab): the page Enter would open, loaded ahead in
    /// a hidden page, and how long to wait for the next keystroke first. A page from history opened at least three
    /// times waits 50 ms; a whole address typed (`Lookout.typedAddress`) waits `Lookout.typedPause`. `rowKind` and
    /// `rowURL` are the bar's top row ("history", or "navigate" for the address typed); nil for nothing.
    public static func ahead(typed: String, rowKind: String, rowURL: String, settings: AppSettings, pc: PC,
                             visits: (String) -> Int) -> (url: String, delay: TimeInterval)? {
        func often(_ address: String) -> Bool { Lookout.historyQualifies(address: address, visits: visits(address)) }
        var found: (url: String, delay: TimeInterval)?
        if rowKind == "history", !rowURL.isEmpty, often(rowURL) {
            found = (rowURL, 0.05)
        } else if rowKind == "navigate" || rowKind.isEmpty, !typed.contains(" "), typed.contains(".") || typed.contains(":"),
                  !rowURL.isEmpty {
            if often(rowURL) {
                found = (rowURL, 0.05)
            } else if Lookout.typedAddress(typed) != nil, Lookout.isSafe(rowURL) {
                found = (rowURL, Lookout.typedPause)
            }
        }
        guard let found, conditions(settings, page: found.url, pc: pc).allows else { return nil }
        return found
    }

    /// A plan as the shell keeps it: one "kind\turl" line per speculation, oldest first.
    public static func plan(_ text: String) -> Lookout.Plan {
        var plan = Lookout.Plan()
        for line in text.split(separator: "\n") {
            let f = line.split(separator: "\t", maxSplits: 1).map(String.init)
            guard f.count == 2, let kind = Lookout.Kind(rawValue: f[0]) else { continue }
            plan.add(.init(url: f[1], kind: kind))
        }
        return plan
    }

    public static func text(_ plan: Lookout.Plan) -> String {
        plan.active.map { "\($0.kind.rawValue)\t\($0.url)" }.joined(separator: "\n")
    }

    /// The script that makes the page's speculation rules match `plan` (Lookout.script), each prerender_until_script
    /// with a prefetch of the same address in an element of its own: an engine that doesn't know the kind drops only
    /// that element, and the prefetch runs none of the page's code either.
    public static func script(_ plan: Lookout.Plan, attribute: String) -> String {
        var rules = Lookout.Plan()
        for s in plan.active where s.kind == .prerenderUntilScript {
            rules.add(.init(url: s.url, kind: .prefetch), limit: Lookout.maxActive * 2)
        }
        var script = Lookout.script(for: plan, attribute: attribute)
        guard !rules.active.isEmpty else { return script }
        // The prefetches' elements go with their own attribute, so each set leaves the other's alone.
        script += "\n" + Lookout.script(for: rules, attribute: attribute + "p")
        return script
    }
}

func pc(_ flags: Int32, _ memoryLoad: Int32) -> LookoutLinks.PC {
    LookoutLinks.PC(incognito: flags & 1 != 0, batterySaver: flags & 2 != 0, metered: flags & 4 != 0, memoryLoad: Int(memoryLoad))
}

/// Lookout (ABI 44): what a rest on `link` in `page` starts, "kind\tlimit" (kind prerender_until_script), or "" for
/// nothing. `settings` is settings.json's text; `flags` 1 incognito, 2 battery saver, 4 metered; `memoryLoad` the
/// percentage of memory in use.
@_cdecl("argo_core_lookout_rest")
public func argo_core_lookout_rest(_ settings: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?, _ link: UnsafePointer<CChar>?,
                                   _ flags: Int32, _ memoryLoad: Int32) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(settings.map { String(cString: $0) }).settings
    guard let r = LookoutLinks.rest(on: string(link), in: string(page), settings: s, pc: pc(flags, memoryLoad)) else {
        return returned("")
    }
    return returned("\(r.kind.rawValue)\t\(r.limit)")
}

/// Lookout (ABI 44): `plan` ("kind\turl" lines) with `url` added as `kind` within `limit` (Lookout.Plan.add), or taken
/// out when `kind` is empty; "" for an empty plan.
@_cdecl("argo_core_lookout_plan")
public func argo_core_lookout_plan(_ plan: UnsafePointer<CChar>?, _ kind: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?,
                                   _ limit: Int32) -> UnsafeMutablePointer<CChar> {
    var p = LookoutLinks.plan(string(plan))
    if let k = Lookout.Kind(rawValue: string(kind)) {
        p.add(.init(url: string(url), kind: k), limit: Int(limit))
    } else {
        p.remove(url: string(url))
    }
    return returned(LookoutLinks.text(p))
}

/// Lookout (ABI 44): the script that makes a page's speculation rules match `plan`, its elements marked with
/// `attribute` (letters, digits and -).
@_cdecl("argo_core_lookout_script")
public func argo_core_lookout_script(_ plan: UnsafePointer<CChar>?, _ attribute: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(LookoutLinks.script(LookoutLinks.plan(string(plan)), attribute: string(attribute)))
}

/// Lookout (ABI 44): 1 when Lookout runs on `page` (the switch is on and the site isn't turned off), else 0.
@_cdecl("argo_core_lookout_site_on")
public func argo_core_lookout_site_on(_ settings: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?) -> Int32 {
    let s = settingsLoaded(settings.map { String(cString: $0) }).settings
    return s.lookout && s.lookoutAllowed(on: string(page)) ? 1 : 0
}

/// Lookout (ABI 47): what a plain left press on `link` in `page` starts, "kind\tlimit" (prerender for the same site,
/// prefetch for another), or "" for nothing. Arguments as argo_core_lookout_rest.
@_cdecl("argo_core_lookout_press")
public func argo_core_lookout_press(_ settings: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?, _ link: UnsafePointer<CChar>?,
                                    _ flags: Int32, _ memoryLoad: Int32) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(settings.map { String(cString: $0) }).settings
    guard let r = LookoutLinks.press(on: string(link), in: string(page), settings: s, pc: pc(flags, memoryLoad)) else {
        return returned("")
    }
    return returned("\(r.kind.rawValue)\t\(r.limit)")
}

/// Lookout (ABI 47): the page the address bar would open, to load ahead for a new tab, "url\tmilliseconds to wait", or
/// "" for none. `typed` is what was typed, `row_kind` and `row_url` the bar's top row; visits come from the history held.
@_cdecl("argo_core_lookout_ahead")
public func argo_core_lookout_ahead(_ settings: UnsafePointer<CChar>?, _ typed: UnsafePointer<CChar>?, _ rowKind: UnsafePointer<CChar>?,
                                    _ rowURL: UnsafePointer<CChar>?, _ flags: Int32, _ memoryLoad: Int32) -> UnsafeMutablePointer<CChar> {
    let s = settingsLoaded(settings.map { String(cString: $0) }).settings
    guard let r = LookoutLinks.ahead(typed: string(typed).trimmingCharacters(in: .whitespaces), rowKind: string(rowKind),
                                     rowURL: string(rowURL), settings: s, pc: pc(flags, memoryLoad),
                                     visits: { History.entries[$0]?.visitCount ?? 0 }) else {
        return returned("")
    }
    return returned("\(r.url)\t\(Int((r.delay * 1000).rounded()))")
}
