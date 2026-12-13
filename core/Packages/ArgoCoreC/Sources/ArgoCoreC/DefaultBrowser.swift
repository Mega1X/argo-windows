import ArgoCore
import Foundation

/// Set as Default Browser on Windows (the Mac's App ▸ Set as Default Browser). Windows lets only the person choose a
/// default browser, in Settings ▸ Apps ▸ Default apps, and lists only browsers an installer registered: the shell opens
/// Argo's page there when it can, and says what happens in the window's notice.
public enum DefaultBrowser {
    public enum Step: String, Sendable {
        /// Argo already opens links from other apps.
        case already
        /// Not installed (a copy run from a folder): Windows doesn't list it.
        case install
        /// Windows' Default apps opens on Argo, to choose it there.
        case choose
    }

    public static func step(registered: Bool, isDefault: Bool) -> Step {
        if isDefault { return .already }
        return registered ? .choose : .install
    }

    /// The notice for a step, short and calm.
    public static func notice(_ step: Step) -> String {
        switch step {
        case .already: return "Argo is your default browser"
        case .install: return "Install Argo to make it your default browser"
        case .choose: return "Choose Argo for web links in Windows Settings"
        }
    }

    /// The page of Windows Settings for an app the installer registered under `name` (RegisteredApplications).
    public static func settingsAddress(registeredName: String) -> String {
        "ms-settings:defaultapps?registeredAppUser=" + (registeredName.addingPercentEncoding(withAllowedCharacters: .alphanumerics) ?? "")
    }
}

/// Set as Default Browser (ABI 59): "step\tnotice\tsettings address" for whether the installer registered Argo and
/// whether it already opens web links; the address only for the choose step.
@_cdecl("argo_core_default_browser")
public func argo_core_default_browser(_ registered: Int32, _ isDefault: Int32) -> UnsafeMutablePointer<CChar> {
    let step = DefaultBrowser.step(registered: registered != 0, isDefault: isDefault != 0)
    let address = step == .choose ? DefaultBrowser.settingsAddress(registeredName: "Argo") : ""
    return returned([step.rawValue, DefaultBrowser.notice(step), address].joined(separator: "\t"))
}
