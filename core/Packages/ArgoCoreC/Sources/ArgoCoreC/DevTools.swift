import ArgoCore
import Foundation

/// Developer Tools, JavaScript Console and Inspect Elements (the Mac's ⌥⌘I, ⌥⌘J and ⌥⌘C): what the DevTools frontend
/// is asked to run for a command, as ArgoCore's DevToolsFrontendCalls asks it on the Mac (its panel switch, or the
/// element picker armed). The shell decides open or close.
public enum DevTools {
    /// The script for `action` ("console", "network", "elements" or "inspect"): run now when the frontend is up,
    /// else once it has loaded. "" for none.
    public static func script(action: String, frontendUp: Bool) -> String {
        var calls = DevToolsFrontendCalls()
        let step = calls.command(action, shows: true, frontendUp: frontendUp)
        // Chrome arms the picker of a frontend that is up itself; CEF's frontend is asked to, as when it opens.
        if action == "inspect" { return DevToolsFrontendCalls.armPicker }
        return (frontendUp ? step.now.script : calls.waiting) ?? ""
    }
}

/// Developer tools (ABI 58): DevTools.script.
@_cdecl("argo_core_devtools_script")
public func argo_core_devtools_script(_ action: UnsafePointer<CChar>?, _ frontendUp: Int32) -> UnsafeMutablePointer<CChar> {
    returned(DevTools.script(action: string(action), frontendUp: frontendUp != 0))
}
