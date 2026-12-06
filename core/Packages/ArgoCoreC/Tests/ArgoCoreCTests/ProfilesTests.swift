import ArgoCore
import Foundation
import Testing

@testable import ArgoCoreC

struct ProfilesTests {
    private func take(_ p: UnsafeMutablePointer<CChar>) -> String {
        defer { argo_core_free(p) }
        return String(cString: p)
    }

    @Test func aSpaceMovesToANewProfileAndBack() throws {
        var d = Spaces.adding(to: SidebarDocument.fresh()).document
        let id = try #require(Spaces.ordered(d).last?.id)
        #expect(Profiles.lines(d) == "\tDefault\t")
        d = Profiles.setting(id, profile: nil, newName: "  Work  ", in: d)
        let profile = try #require(d.profiles?.first)
        #expect(profile.name == "Work")
        let space = try #require(d.spaces.first { $0.id == id })
        #expect(space.profileID == profile.id)
        #expect(Profiles.folder(of: space, in: d) == "Profile \(profile.id.uuidString)")
        #expect(Profiles.lines(d).split(separator: "\n").last == "\(profile.id.uuidString)\tWork\tProfile \(profile.id.uuidString)"[...])
        #expect(Spaces.lines(d).split(separator: "\n").last?.contains("\tProfile \(profile.id.uuidString)\t") == true)
        // A name of only spaces, and a profile the file doesn't list, change nothing.
        #expect(Profiles.setting(id, profile: nil, newName: "   ", in: d) == d)
        #expect(Profiles.setting(id, profile: UUID(), newName: nil, in: d) == d)
        // Default again: the profile stays for other spaces.
        let back = Profiles.setting(id, profile: nil, newName: nil, in: d)
        #expect(back.spaces.first { $0.id == id }?.profileID == nil && back.profiles?.count == 1)
        #expect(Spaces.lines(back).split(separator: "\n").last?.split(separator: "\t", omittingEmptySubsequences: false)[7] == "")
    }

    @Test func throughTheCFunctions() throws {
        let json = take(argo_core_sidebar_add_space(nil))
        let spaces = take(argo_core_sidebar_spaces(json)).split(separator: "\n")
        try #require(spaces.count == 2)
        let second = String(spaces[1].prefix(36))
        let made = take(argo_core_sidebar_space_profile(json, second, "", "Work"))
        let lines = take(argo_core_sidebar_profiles(made)).split(separator: "\n")
        try #require(lines.count == 2, "profiles: \(lines)")
        #expect(lines[1].contains("\tWork\tProfile "))
        let profile = String(lines[1].prefix(36))
        let other = String(spaces[0].prefix(36))
        let both = take(argo_core_sidebar_space_profile(made, other, profile, ""))
        #expect(take(argo_core_sidebar_spaces(both)).split(separator: "\n").allSatisfy { $0.contains("\tProfile \(profile)\t") })
        #expect(take(argo_core_sidebar_space_profile(both, other, "not an id", "")) == both)
    }

    @Test func theBarOffersANewProfile() {
        let rows = CommandBar.rows(for: "new profile", tabs: [], shown: nil, history: [], engine: .google)
        #expect(rows.rows.first?.kind == .command && rows.rows.first?.url == "newProfile")
    }
}
