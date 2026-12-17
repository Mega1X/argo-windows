import ArgoCore
import Foundation

/// The settings page's rows that live in Chromium rather than settings.json, as on the Mac: Settings ▸ Privacy ▸
/// Secure DNS (ArgoCore SecureDNS, Chromium's Local State dns_over_https.mode and .templates, one value for the whole
/// app) and Settings ▸ Profiles ▸ "Check spelling while typing" (ArgoCore SpellCheck, browser.enable_spellchecking in
/// each profile). Argo keeps no copy: the shell reads them from the engine and writes them back.
public enum EngineSettings {
    /// A choice's value for each menu row: "automatic", "off", "p0"… for SecureDNSProvider.all, "custom".
    static func value(of choice: SecureDNSChoice) -> String {
        switch choice {
        case .automatic: return "automatic"
        case .off: return "off"
        case .custom: return "custom"
        case .provider(let p): return "p\(SecureDNSProvider.all.firstIndex(of: p) ?? 0)"
        }
    }

    /// The two rows, for what the engine holds now: `mode` and `templates` as Local State has them ("" for unset),
    /// `managed` when a policy sets them, `spellCheck` for the shown space's profile.
    public static func rows(mode: String, templates: String, managed: Bool, spellCheck: Bool) -> [SettingsPage.Row] {
        let prefs = SecureDNSPrefs(mode: mode, templates: templates)
        let chosen = value(of: prefs.choice)
        var options: [(String, String)] = [("automatic", "Automatic"), ("off", "Off")]
        options += SecureDNSProvider.all.map { (value(of: .provider($0)), $0.name) }
        // A custom server chosen elsewhere (chrome://settings) shows as itself; the page has no field to type one.
        if chosen == "custom" {
            let servers = SecureDNS(mode: mode, templates: templates).servers.joined(separator: ", ")
            options.append(("custom", servers.isEmpty ? "Custom" : "Custom (\(servers))"))
        }
        var detail = SecureDNS(mode: mode.isEmpty ? "automatic" : mode, templates: templates).summary
        if managed { detail = "Your organization sets this. " + detail }
        return [
            SettingsPage.Row(section: "Privacy", key: "secureDNS", kind: .choice, value: chosen, label: "Secure DNS",
                             detail: detail, options: options),
            SettingsPage.Row(section: "Profile", key: "spellCheck", kind: .toggle, value: spellCheck ? "1" : "0",
                             label: "Check spelling while typing",
                             detail: "Misspelled words in text fields are underlined, for pages in this space’s profile."),
        ]
    }

    /// What to write for the page's change: "secureDNS" gives "mode\ttemplates", "spellCheck" the pref's JSON
    /// ("true"/"false"); nil for anything else (custom can't be picked here).
    public static func change(_ key: String, to value: String) -> String? {
        switch key {
        case "secureDNS":
            let choice: SecureDNSChoice
            switch value {
            case "automatic": choice = .automatic
            case "off": choice = .off
            default:
                guard value.hasPrefix("p"), let index = Int(value.dropFirst()), SecureDNSProvider.all.indices.contains(index)
                else { return nil }
                choice = .provider(SecureDNSProvider.all[index])
            }
            guard let prefs = SecureDNSPrefs(choice) else { return nil }
            return "\(prefs.mode)\t\(prefs.templates)"
        case "spellCheck":
            guard value == "1" || value == "0" else { return nil }
            return SpellCheck.json(on: value == "1")
        default: return nil
        }
    }

    /// The log's line for what is in effect ("automatic, no provider (system resolver)").
    public static func secureDNSLine(mode: String, templates: String) -> String {
        SecureDNS(mode: mode, templates: templates).line
    }
}

/// Secure DNS and spell check (ABI 77): the settings page's two rows, as SettingsPage.lines does them.
@_cdecl("argo_core_engine_settings_rows")
public func argo_core_engine_settings_rows(_ mode: UnsafePointer<CChar>?, _ templates: UnsafePointer<CChar>?,
                                           _ managed: Int32, _ spellCheck: Int32) -> UnsafeMutablePointer<CChar> {
    let rows = EngineSettings.rows(mode: string(mode), templates: string(templates), managed: managed != 0,
                                   spellCheck: spellCheck != 0)
    return returned(rows.map { r in
        [r.section, r.key, r.kind.rawValue, r.value, r.label, r.detail,
         r.options.map { "\($0.0)=\($0.1)" }.joined(separator: "|")].joined(separator: "\t")
    }.joined(separator: "\n"))
}

/// Secure DNS and spell check (ABI 77): what to write for the page's change, "" for none.
@_cdecl("argo_core_engine_setting")
public func argo_core_engine_setting(_ key: UnsafePointer<CChar>?, _ value: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(EngineSettings.change(string(key), to: string(value)) ?? "")
}

/// Secure DNS (ABI 77): the log's line for what is in effect.
@_cdecl("argo_core_secure_dns_line")
public func argo_core_secure_dns_line(_ mode: UnsafePointer<CChar>?, _ templates: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(EngineSettings.secureDNSLine(mode: string(mode), templates: string(templates)))
}
