import ArgoCore
@testable import ArgoCoreC
import Foundation
import Testing

/// A Little Window's profile, remembered for its site.
struct LittleProfilesTests {
    @Test func aPickIsKeptForItsSiteBesideTheRest() throws {
        let work = UUID()
        let kept = try #require(LittleProfiles.remembering(work, for: "https://www.example.com/a?b", in: #"{"littleWindowSize": "{900, 600}"}"#))
        #expect(LittleProfiles.kept(kept).profile(for: "https://example.com/other") == RememberedProfile(id: work))
        #expect(LittleWindowSize.size(kept)?.width == 900)
        #expect(LittleProfiles.remembering(work, for: "https://example.com/", in: kept) == nil)
        let back = try #require(LittleProfiles.remembering(nil, for: "https://example.com/", in: kept))
        #expect(LittleProfiles.kept(back).profile(for: "https://example.com/") == RememberedProfile(id: nil))
        // A file that can't be read is left alone, and a page without a site is nothing to remember.
        #expect(LittleProfiles.remembering(work, for: "https://example.com/", in: "{broken") == nil)
        #expect(LittleProfiles.remembering(work, for: "about:blank", in: nil) == nil)
        #expect(LittleProfiles.remembering(work, for: "https://example.com/", in: nil) != nil)
    }

    @Test func aLinkOpensForASpaceOnItsProfile() throws {
        var sidebar = SidebarDocument.fresh()
        let profile = BrowserProfile(id: UUID(), name: "Office")
        sidebar.profiles = [profile]
        let home = try #require(sidebar.spaces.first)
        var other = try #require(SidebarDocument.fresh().spaces.first)
        other.id = UUID()
        sidebar.spaces.append(other)
        sidebar.spaces[sidebar.spaces.count - 1].profileID = profile.id
        let work = try #require(sidebar.spaces.last)
        let picks = LittleProfiles.kept(LittleProfiles.remembering(profile.id, for: "https://example.com/", in: nil))
        #expect(picks.space(for: "https://example.com/x", lastUsed: home.id, in: sidebar.spaces) == work.id)
        #expect(picks.space(for: "https://example.com/x", lastUsed: work.id, in: sidebar.spaces) == nil)
        #expect(picks.space(for: "https://other.example/", lastUsed: home.id, in: sidebar.spaces) == nil)
    }
}
