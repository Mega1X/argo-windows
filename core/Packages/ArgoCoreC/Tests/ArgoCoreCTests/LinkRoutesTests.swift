import ArgoCore
import Foundation
import Testing
@testable import ArgoCoreC

/// Air Traffic Control: routes edited on Windows are the Mac's, and links follow them.
@Suite struct LinkRoutesTests {
    private func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    private func hex(_ text: String) -> String { text.utf8.map { String(format: "%02x", $0) }.joined() }

    @Test func aRouteIsKeptAndFollowed() throws {
        let work = UUID(), meet = try #require(AppSettings().linkRoutes.first)
        let edited = """
        {"default": "recent", "routes": [{"id": "new", "match": "contains", "text": "example.org", "to": "space:\(work.uuidString)"},
        {"id": "\(meet.id.uuidString)", "match": "equals", "text": "meet.google.com", "to": "little"}]}
        """
        let json = try #require(SettingsPage.setting("linkRoutes", to: hex(edited), in: nil))
        let settings = settingsLoaded(json).settings
        #expect(settings.linkRoutes.count == 2 && settings.linkRoutes[1].id == meet.id && settings.linkRoutes[1].match == .equals)
        #expect(settings.defaultLinkDestination == .mostRecentSpace)
        #expect(ExternalLinks.destination("https://www.example.org/a", settings: json) == "space\t\(work.uuidString)")
        #expect(ExternalLinks.destination("https://meet.google.com/", settings: json) == "little\t")
        #expect(ExternalLinks.destination("https://other.example/", settings: json) == "recent")
    }

    @Test func whatIsntAPlaceIsRefused() {
        for bad in ["", "{}", #"{"default": "moon", "routes": []}"#, #"{"default": "space:1", "routes": []}"#,
                    #"{"default": "recent", "routes": [{"id": "", "match": "like", "text": "", "to": "recent"}]}"#] {
            #expect(SettingsPage.setting("linkRoutes", to: hex(bad), in: nil) == nil)
        }
        #expect(SettingsPage.setting("linkRoutes", to: "zz", in: nil) == nil)
    }

    @Test func everyPlaceComesBack() {
        let id = UUID()
        for place in [LinkDestination.mostRecentSpace, .space(id), .littleWindowInUse, .littleWindow(space: id)] {
            #expect(LinkRoutes.destination(LinkRoutes.place(place)) == place)
        }
    }

    @Test func aTypedAddressGoesToTheSpaceOfItsRoute() throws {
        let sidebar = Spaces.adding(to: SidebarDocument.fresh()).document
        let file = take(encoded(sidebar))
        let work = try #require(sidebar.spaces.last?.id)
        func settings(_ space: UUID) throws -> String {
            let routes = #"{"default": "space:\#(work)", "routes": [{"id": "", "match": "contains", "text": "example.org", "to": "space:\#(space)"}, {"id": "", "match": "contains", "text": "example.net", "to": "little"}]}"#
            return try #require(SettingsPage.setting("linkRoutes", to: hex(routes), in: nil))
        }
        let routed = try settings(work)
        #expect(take(argo_core_typed_space(routed, file, "https://example.org/a")) == work.uuidString)
        // The default place and a Little Window are for links from other apps.
        #expect(take(argo_core_typed_space(routed, file, "https://example.com/")).isEmpty)
        #expect(take(argo_core_typed_space(routed, file, "https://example.net/")).isEmpty)
        // A space that is gone, and no files at all.
        #expect(take(argo_core_typed_space(try settings(UUID()), file, "https://example.org/")).isEmpty)
        #expect(take(argo_core_typed_space(nil, nil, "https://example.org/")).isEmpty)
    }

    @Test func thePageHasTheSpaces() throws {
        let sidebar = Spaces.adding(to: SidebarDocument.fresh()).document
        let text = take(argo_core_link_routes(nil, take(encoded(sidebar))))
        let state = try #require(try JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any])
        #expect((state["spaces"] as? [[String]])?.count == sidebar.spaces.count)
        #expect(state["default"] as? String == "little" && (state["routes"] as? [[String: String]])?.first?["text"] == "meet.google.com")
        #expect(SettingsPage.rows(nil).contains { $0.key == "linkRoutesOpen" && $0.kind == .button })
        #expect(CommandBar.rows(for: "air traffic", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "linkRoutes")
    }
}
