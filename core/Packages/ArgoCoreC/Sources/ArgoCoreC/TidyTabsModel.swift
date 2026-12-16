import ArgoCore
import Foundation

/// Tidy Tabs (Arc Max's createUnpinnedTabGroups, the Mac's TidyTabsService) with Windows' on-device model: whether
/// Today's divider offers it, the Mac's request for Today's loose tabs, and the groups its answer makes. The shell
/// names its tabs and groups by keys of its own; the model runs in argo-model.exe on this PC.
public enum TidyTabsModel {
    /// The Mac's guided answer (one group name per tab, in order) as Windows' model takes it.
    public static let schema = #"{"type":"object","properties":{"assignments":{"type":"array","items":{"type":"object","properties":{"tab":{"type":"integer"},"group":{"type":"string"}},"required":["tab","group"]}}},"required":["assignments"]}"#

    static func keys(_ text: String) -> [String] {
        text.split(whereSeparator: \.isNewline).map(String.init).filter { !$0.isEmpty }
    }

    /// Whether Today's divider offers Tidy: `today` tabs in all, `loose` of them in no group (keys), `tidied` the
    /// keys of the loose tabs the last run saw (nil before any run).
    public static func offers(settings: AppSettings, today: Int, loose: [String], tidied: [String]?) -> Bool {
        settings.tidyTabs && TidyTabs.offers(todayTabs: today, looseTabs: loose, tidied: tidied.map(Set.init))
    }

    /// argo-model.exe's request, as JSON {"state": "ok", "instructions", "prompt", "schema", "keys", "groups"}:
    /// `tabs` "key\ttitle\turl" lines of Today's loose tabs in order, `groups` "key\tname" lines of Today's groups,
    /// `tidied` the keys the last run saw (unseen tabs go first), `budget` the prompt's bytes. {"state": "off"} until
    /// Settings ▸ Max turns Tidy Tabs on, {"state": "empty"} with no tab to ask about.
    public static func request(settings: AppSettings, tabs: String, groups: String, tidied: String?,
                               budget: Int = TidyTabs.fallbackPromptBytes) -> String {
        guard settings.tidyTabs else { return AskModel.json(["state": "off"]) }
        var byKey: [String: TidyTabs.Tab] = [:]
        var order: [String] = []
        for line in keys(tabs) {
            let parts = line.split(separator: "\t", omittingEmptySubsequences: false).map(String.init)
            guard parts.count >= 2, byKey[parts[0]] == nil else { continue }
            let url = parts.count > 2 ? parts[2] : ""
            byKey[parts[0]] = TidyTabs.Tab(id: UUID(), title: parts[1], host: URL(string: url)?.host ?? "")
            order.append(parts[0])
        }
        let ordered = TidyTabs.requestOrder(looseTabs: order, tidied: tidied.map { Set(keys($0)) })
        let existing = keys(groups).compactMap { line -> (String, String)? in
            let parts = line.split(separator: "\t", maxSplits: 1, omittingEmptySubsequences: false).map(String.init)
            return parts.count == 2 ? (parts[0], parts[1]) : nil
        }
        guard let fitted = TidyTabs.request(tabs: ordered.compactMap { byKey[$0] }, existingGroups: [],
                                            maximumBytes: max(256, min(budget, TidyTabs.maximumPromptBytes))) else {
            return AskModel.json(["state": "empty"])
        }
        let keyOf = Dictionary(uniqueKeysWithValues: ordered.compactMap { k in byKey[k].map { ($0.id, k) } })
        return AskModel.json([
            "state": "ok", "instructions": TidyTabs.instructions, "prompt": fitted.prompt, "schema": schema,
            "keys": fitted.tabs.compactMap { keyOf[$0.id] },
            "groups": existing.map { ["key": $0.0, "name": $0.1] },
        ])
    }

    /// The groups the model's `output` makes, for `request`, as JSON: {"newGroups": [{"name", "tabs": [keys]}],
    /// "joins": [{"group": key, "tabs": [keys]}], "proposed": names the model gave}, the Mac's plan: ids in range and
    /// used once, a name of a group Today has joins it, one-tab groups dropped when the model named each tab.
    /// {"state": "invalid"} when it isn't an answer.
    public static func plan(request: String, output: String) -> String {
        guard let r = AskModel.object(request), let tabKeys = r["keys"] as? [String],
              let answer = AskModel.object(output), let list = answer["assignments"] as? [[String: Any]] else {
            return AskModel.json(["state": "invalid"])
        }
        let groups = (r["groups"] as? [[String: String]] ?? []).compactMap { g -> (key: String, name: String)? in
            guard let key = g["key"], let name = g["name"] else { return nil }
            return (key, name)
        }
        let existing = groups.map { TidyTabs.ExistingGroup(id: UUID(), name: $0.name) }
        let assignments = list.compactMap { a -> (tab: Int, group: String)? in
            guard let tab = (a["tab"] as? NSNumber)?.intValue, let group = a["group"] as? String else { return nil }
            return (tab, group)
        }
        let proposals = TidyTabs.proposals(assignments)
        let plan = TidyTabs.plan(proposals, tabCount: tabKeys.count, existingGroups: existing)
        let groupKey = Dictionary(uniqueKeysWithValues: zip(existing.map(\.id), groups.map(\.key)))
        return AskModel.json([
            "state": "ok",
            "newGroups": plan.newGroups.map { ["name": $0.name, "tabs": $0.tabs.map { tabKeys[$0] }] as [String: Any] },
            "joins": existing.compactMap { g -> [String: Any]? in
                guard let tabs = plan.joins[g.id], let key = groupKey[g.id] else { return nil }
                return ["group": key, "tabs": tabs.map { tabKeys[$0] }]
            },
            "proposed": TidyTabs.distinctNames(proposals),
        ])
    }
}

/// Tidy Tabs (ABI 73): whether Today's divider offers Tidy (TidyTabsModel.offers); `tidied` nil before any run.
@_cdecl("argo_core_tidy_tabs_offers")
public func argo_core_tidy_tabs_offers(_ settings: UnsafePointer<CChar>?, _ today: Int32, _ loose: UnsafePointer<CChar>?,
                                       _ tidied: UnsafePointer<CChar>?) -> Int32 {
    TidyTabsModel.offers(settings: settingsLoaded(settings.map { String(cString: $0) }).settings, today: Int(today),
                         loose: TidyTabsModel.keys(string(loose)), tidied: tidied.map { TidyTabsModel.keys(String(cString: $0)) })
        ? 1 : 0
}

/// Tidy Tabs (ABI 73): argo-model.exe's request (TidyTabsModel.request).
@_cdecl("argo_core_tidy_tabs_request")
public func argo_core_tidy_tabs_request(_ settings: UnsafePointer<CChar>?, _ tabs: UnsafePointer<CChar>?,
                                        _ groups: UnsafePointer<CChar>?, _ tidied: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(TidyTabsModel.request(settings: settingsLoaded(settings.map { String(cString: $0) }).settings,
                                   tabs: string(tabs), groups: string(groups), tidied: tidied.map { String(cString: $0) }))
}

/// Tidy Tabs (ABI 73): the groups the model's output makes (TidyTabsModel.plan).
@_cdecl("argo_core_tidy_tabs_plan")
public func argo_core_tidy_tabs_plan(_ request: UnsafePointer<CChar>?, _ output: UnsafePointer<CChar>?)
    -> UnsafeMutablePointer<CChar> {
    returned(TidyTabsModel.plan(request: string(request), output: string(output)))
}
