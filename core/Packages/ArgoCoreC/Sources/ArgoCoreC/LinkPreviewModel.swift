import ArgoCore
import Foundation

/// 5-Second Previews (Arc Max's hover cards, the Mac's LinkSummaryService) with Windows' on-device model: which card
/// a rested hover opens, each fetch hop the preview may make, the Mac's prompt for the fetched page and the card its
/// answer makes. The model runs in argo-model.exe on this PC; only the linked page itself is fetched.
public enum LinkPreviewModel {
    /// The Mac's guided answer (Arc's fields) as Windows' model takes it.
    public static let schema = #"{"type":"object","properties":{"blocked":{"type":"boolean","description":"Does this page ask the user to enable Javascript or complete a security check before accessing the content?"},"userQuestion":{"type":"string","description":"1-word question to focus the rest of the answer card upon; based on the User search query in the request. Empty when no search query is supplied."},"quickSummary":{"type":"string","description":"3-8 words the user is most likely to want to know, beyond the page's title. Provide a fact or opinion, not just a title."},"details":{"type":"array","minItems":2,"maxItems":4,"description":"2-4 key points, solutions or items.","items":{"type":"object","properties":{"label":{"type":"string","description":"e.g. \"Price:\", \"Story:\", \"Solution 1:\", \"Highlights:\", \"Criticism:\""},"icon":{"type":"string","description":"Relevant SF Symbol systemName, e.g. \"fork.knife\""},"info":{"type":"string","description":"5-10 word summary, extremely concise"}},"required":["label","icon","info"]}}},"required":["blocked","quickSummary","details"]}"#

    /// Whether resting on a link may open a card at all (Shift held, or a page Arc previews on), with the setting on.
    public static func mayOpen(settings: AppSettings, page: String, shiftHeld: Bool) -> Bool {
        settings.fiveSecondPreviews && LinkSummaryPolicy.mayOpen(page: URL(string: page), shiftHeld: shiftHeld)
    }

    /// The page script for a rest at `x`, `y` (fractions of the view): the link there, its rect and whether it is one
    /// of Arc's links for the page's site.
    public static func hoverScript(x: Double, y: Double, page: String) -> String {
        LinkSummaryPolicy.hoverScript(pointer: CGPoint(x: x, y: y), site: LinkSummaryPolicy.autoSite(page: URL(string: page)))
    }

    /// The card a rest opens: "summary", "link" (the small card for a link within the site) or "" for none, also for
    /// a link that can't be previewed (not a public web page, or the page itself).
    public static func kind(link: String, page: String, shiftHeld: Bool, arcLink: Bool) -> String {
        guard let url = URL(string: link), LinkSummaryPolicy.canPreview(link: url, page: URL(string: page)) else { return "" }
        switch LinkSummaryPolicy.kind(link: url, page: URL(string: page), shiftHeld: shiftHeld, arcLink: arcLink) {
        case .summary: return "summary"
        case .link: return "link"
        case nil: return ""
        }
    }

    /// The address a fetch hop may ask for (`raw` against `base`), "" when the preview may not go there.
    public static func target(_ raw: String, base: String, httpsOnly: Bool) -> String {
        LinkSummaryFetchPolicy.target(raw, relativeTo: URL(string: base), httpsOnly: httpsOnly)?.absoluteString ?? ""
    }

    static func content(_ html: String) -> LinkSummaryContent.Extracted {
        LinkSummaryContent.extractText(from: String(html.prefix(LinkSummaryContent.maxHTMLLength)))
    }

    /// argo-model.exe's request for the fetched page at `url`, as JSON {"state": "ok", "instructions", "prompt",
    /// "schema", "title"}; {"state": "off"} until Settings ▸ Max turns 5-Second Previews on. `page` is the page the
    /// link was on (a Google search lends its query), `compact` the Mac's shorter second try.
    public static func request(settings: AppSettings, url: String, html: String, page: String, language: String,
                               compact: Bool) -> String {
        guard settings.fiveSecondPreviews else { return AskModel.json(["state": "off"]) }
        var extracted = content(html)
        if compact { extracted.bodyText = String(extracted.bodyText.prefix(LinkSummaryContent.maxContentLength / 2)) }
        return AskModel.json([
            "state": "ok", "instructions": LinkSummaryPrompt.instructions, "schema": schema,
            "prompt": LinkSummaryPrompt.prompt(url: url, content: extracted,
                                               searchQuery: LinkSummaryPolicy.searchQuery(page: URL(string: page)),
                                               language: language),
            "title": extracted.title ?? "",
        ])
    }

    /// The check's stand-in for the model (ARGO_TIDY_FAKE_MODEL=1, as on the Mac): the page's description and first
    /// sentences, as the model's output.
    public static func fakeOutput(html: String) -> String {
        let answer = LinkSummaryPrompt.fakeAnswer(content: content(html))
        return AskModel.json([
            "blocked": answer.blocked, "quickSummary": answer.quickSummary ?? "",
            "details": answer.details.map { ["label": $0.label, "icon": $0.icon, "info": $0.info] },
        ])
    }

    /// The card for the model's `output`, as JSON {"title", "host", "quickSummary", "details": [{"label", "icon",
    /// "info"}]}, or {"state": "none"} for Arc's "No preview available".
    public static func card(link: String, title: String, output: String) -> String {
        guard let url = URL(string: link), let object = AskModel.object(output) else { return AskModel.json(["state": "none"]) }
        let details = (object["details"] as? [[String: Any]] ?? []).map {
            LinkSummaryResult.Detail(label: $0["label"] as? String ?? "", icon: $0["icon"] as? String ?? "",
                                     info: $0["info"] as? String ?? "")
        }
        let answer = LinkSummaryPrompt.Answer(blocked: object["blocked"] as? Bool ?? false,
                                              userQuestion: object["userQuestion"] as? String,
                                              quickSummary: object["quickSummary"] as? String, details: details)
        guard let result = LinkSummaryPrompt.result(url: url, title: title.isEmpty ? nil : title, answer: answer, final: true)
        else { return AskModel.json(["state": "none"]) }
        return AskModel.json([
            "state": "ok", "title": result.title, "host": result.host, "quickSummary": result.quickSummary ?? "",
            "details": result.details.map { ["label": $0.label, "icon": $0.icon, "info": $0.info] },
        ])
    }

    static func escaped(_ s: String) -> String {
        s.replacingOccurrences(of: "&", with: "&amp;").replacingOccurrences(of: "<", with: "&lt;")
            .replacingOccurrences(of: ">", with: "&gt;").replacingOccurrences(of: "\"", with: "&quot;")
    }

    /// The card as a page for the overlay: `state` "loading" (its title and address while the page is read),
    /// "link" (the small card), "none" ("No preview available") or "ok" with `card` (card(link:title:output:)).
    public static func page(state: String, link: String, card: String) -> String {
        let url = URL(string: link)
        let object = AskModel.object(card) ?? [:]
        let host = (object["host"] as? String) ?? url.map(LinkSummaryPrompt.displayHost) ?? ""
        let title = (object["title"] as? String).flatMap { $0.isEmpty ? nil : $0 } ?? host
        var body = ""
        switch state {
        case "link":
            body = "<div class=t>\(escaped(url.map(LinkSummaryPolicy.displayAddress) ?? link))</div>"
        case "loading":
            body = "<div class=t>\(escaped(host))</div><div class=bar></div><div class=bar short></div><div class=bar></div>"
        case "ok":
            body = "<div class=t>\(escaped(title))</div><div class=h>\(escaped(host))</div>"
            if let quick = object["quickSummary"] as? String, !quick.isEmpty { body += "<p class=q>\(escaped(quick))</p>" }
            for d in object["details"] as? [[String: Any]] ?? [] {
                let glyph = SpaceIcons.glyph(for: d["icon"] as? String) ?? "\u{E8FD}"
                body += "<div class=r><span class=i>\(escaped(glyph))</span><span><b>\(escaped(d["label"] as? String ?? ""))</b> "
                    + "\(escaped(d["info"] as? String ?? ""))</span></div>"
            }
        default:
            body = "<div class=t>\(escaped(host))</div><p class=e>No preview available</p>"
        }
        return """
        <!doctype html><meta charset=utf-8><title>Preview</title><style>
        html,body{margin:0;background:transparent;overflow:hidden}
        .c{box-sizing:border-box;width:300px;margin:0;padding:15px 15px 16px;border-radius:12px;background:rgba(255,255,255,.96);
        border:1px solid rgba(17,24,39,.12);font:13px/18.5px "Segoe UI",sans-serif;color:#111827}
        .t{font-weight:600;font-size:14px;line-height:20px;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
        .h{color:#4B5563;font-size:12px;margin-bottom:6px}.q{margin:6px 0}.e{color:#4B5563;margin:6px 0 0}
        .r{display:flex;gap:8px;margin-top:6px}.i{font-family:"Segoe Fluent Icons","Segoe MDL2 Assets";color:#1F4E79;width:16px;flex:none;padding-top:2px}
        .bar{height:10px;border-radius:6px;background:rgba(17,24,39,.08);margin-top:10px}.short{width:60%}
        </style><div class=c>\(body)</div>
        """
    }
}

/// 5-Second Previews (ABI 75): whether a rest may open a card (LinkPreviewModel.mayOpen).
@_cdecl("argo_core_link_preview_may_open")
public func argo_core_link_preview_may_open(_ settings: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?,
                                            _ shift: Int32) -> Int32 {
    LinkPreviewModel.mayOpen(settings: settingsLoaded(settings.map { String(cString: $0) }).settings, page: string(page),
                             shiftHeld: shift != 0) ? 1 : 0
}

/// 5-Second Previews (ABI 75): the page script for a rest (LinkPreviewModel.hoverScript).
@_cdecl("argo_core_link_preview_hover_script")
public func argo_core_link_preview_hover_script(_ x: Double, _ y: Double, _ page: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(LinkPreviewModel.hoverScript(x: x, y: y, page: string(page)))
}

/// 5-Second Previews (ABI 75): the card a rest opens (LinkPreviewModel.kind).
@_cdecl("argo_core_link_preview_kind")
public func argo_core_link_preview_kind(_ link: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?, _ shift: Int32,
                                        _ arc: Int32) -> UnsafeMutablePointer<CChar> {
    returned(LinkPreviewModel.kind(link: string(link), page: string(page), shiftHeld: shift != 0, arcLink: arc != 0))
}

/// 5-Second Previews (ABI 75): the address a fetch hop may ask for (LinkPreviewModel.target).
@_cdecl("argo_core_link_preview_target")
public func argo_core_link_preview_target(_ raw: UnsafePointer<CChar>?, _ base: UnsafePointer<CChar>?, _ https: Int32)
    -> UnsafeMutablePointer<CChar> {
    returned(LinkPreviewModel.target(string(raw), base: string(base), httpsOnly: https != 0))
}

/// 5-Second Previews (ABI 75): argo-model.exe's request for the fetched page (LinkPreviewModel.request).
@_cdecl("argo_core_link_preview_request")
public func argo_core_link_preview_request(_ settings: UnsafePointer<CChar>?, _ url: UnsafePointer<CChar>?,
                                           _ html: UnsafePointer<CChar>?, _ page: UnsafePointer<CChar>?,
                                           _ language: UnsafePointer<CChar>?, _ compact: Int32) -> UnsafeMutablePointer<CChar> {
    returned(LinkPreviewModel.request(settings: settingsLoaded(settings.map { String(cString: $0) }).settings,
                                      url: string(url), html: string(html), page: string(page), language: string(language),
                                      compact: compact != 0))
}

/// 5-Second Previews (ABI 75): the check's stand-in for the model (LinkPreviewModel.fakeOutput).
@_cdecl("argo_core_link_preview_fake")
public func argo_core_link_preview_fake(_ html: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(LinkPreviewModel.fakeOutput(html: string(html)))
}

/// 5-Second Previews (ABI 75): the card for the model's output (LinkPreviewModel.card).
@_cdecl("argo_core_link_preview_card")
public func argo_core_link_preview_card(_ link: UnsafePointer<CChar>?, _ title: UnsafePointer<CChar>?,
                                        _ output: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(LinkPreviewModel.card(link: string(link), title: string(title), output: string(output)))
}

/// 5-Second Previews (ABI 75): the card as a page (LinkPreviewModel.page).
@_cdecl("argo_core_link_preview_page")
public func argo_core_link_preview_page(_ state: UnsafePointer<CChar>?, _ link: UnsafePointer<CChar>?,
                                        _ card: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(LinkPreviewModel.page(state: string(state), link: string(link), card: string(card)))
}
