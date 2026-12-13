import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

/// The DevTools frontend's scripts for the Mac's developer commands.
struct DevToolsTests {
    func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aPanelIsShownWhetherTheFrontendIsUpOrStillLoading() {
        #expect(take(argo_core_devtools_script("console", 1)) == "InspectorFrontendAPI.showPanel('console')")
        #expect(take(argo_core_devtools_script("console", 0)) == "InspectorFrontendAPI.showPanel('console')")
        #expect(take(argo_core_devtools_script("network", 0)) == "InspectorFrontendAPI.showPanel('network')")
    }

    @Test func inspectArmsThePicker() {
        #expect(take(argo_core_devtools_script("inspect", 0)) == DevToolsFrontendCalls.armPicker)
        #expect(take(argo_core_devtools_script("inspect", 1)) == DevToolsFrontendCalls.armPicker)
    }

    @Test func otherActionsRunNothing() {
        #expect(take(argo_core_devtools_script("", 1)).isEmpty)
        #expect(take(argo_core_devtools_script("toggle", 0)).isEmpty)
    }
}
