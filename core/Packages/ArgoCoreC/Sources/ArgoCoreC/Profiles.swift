import ArgoCore
import Foundation

/// A space's profile (Space ▸ Profile on the Mac): logins, cookies and site storage kept apart from the Default
/// profile's, in Chromium's folder `BrowserProfile.directoryName`. Windows keeps the Mac's file: `profiles` in
/// sidebar.json and `profileID` on each space.
public enum Profiles {
    /// One line per profile, "id<TAB>name<TAB>folder", Default first with an empty id and folder.
    public static func lines(_ document: SidebarDocument) -> String {
        let clean = { (text: String) in
            text.replacingOccurrences(of: "\t", with: " ").replacingOccurrences(of: "\n", with: " ")
                .replacingOccurrences(of: "\r", with: " ")
        }
        let first = "\t\(clean(ProfileNames.name(of: nil, profiles: [], defaultProfileName: document.defaultProfileName)))\t"
        return ([first] + (document.profiles ?? []).map { "\($0.id.uuidString)\t\(clean($0.name))\t\($0.directoryName)" })
            .joined(separator: "\n")
    }

    /// The Chromium folder of the space's profile; empty for Default, and for a profile the file doesn't list.
    public static func folder(of space: Space, in document: SidebarDocument) -> String {
        guard let id = space.profileID, let profile = document.profiles?.first(where: { $0.id == id }) else { return "" }
        return profile.directoryName
    }

    /// The space in profile `profile` (nil: Default), or in a new profile named `newName` when one is given, as the
    /// Mac's editor does with New Profile…. A name of only spaces, or a profile the file doesn't list, changes nothing.
    public static func setting(_ space: UUID, profile: UUID?, newName: String?, in document: SidebarDocument)
        -> SidebarDocument {
        var document = document
        guard let i = document.spaces.firstIndex(where: { $0.id == space }) else { return document }
        var chosen = profile
        if let typed = newName, !typed.isEmpty {
            guard let name = ProfileNames.cleaned(typed) else { return document }
            let created = BrowserProfile(id: UUID(), name: name)
            document.profiles = (document.profiles ?? []) + [created]
            chosen = created.id
        } else if let id = profile, !(document.profiles ?? []).contains(where: { $0.id == id }) {
            return document
        }
        document.spaces[i].profileID = chosen
        return document
    }
}

@_cdecl("argo_core_sidebar_profiles")
public func argo_core_sidebar_profiles(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(Profiles.lines(document(json)))
}

@_cdecl("argo_core_sidebar_space_profile")
public func argo_core_sidebar_space_profile(_ json: UnsafePointer<CChar>?, _ space: UnsafePointer<CChar>?,
                                            _ profile: UnsafePointer<CChar>?,
                                            _ newName: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(space)) else { return encoded(document(json)) }
    let chosen = UUID(uuidString: string(profile))
    if chosen == nil, !string(profile).isEmpty { return encoded(document(json)) }
    return encoded(Profiles.setting(id, profile: chosen, newName: string(newName), in: document(json)))
}
