import ArgoCore
import Foundation

/// A folder's icon from Change Icon ▸ (the Mac's FolderSymbol, kept in sidebar.json). Windows shows an emoji for each, as it
/// does for a space's symbols.
public enum FolderIcons {
    static func look(_ symbol: FolderSymbol) -> (title: String, emoji: String) {
        switch symbol {
        case .star: ("Star", "\u{2B50}")
        case .bookmark: ("Bookmark", "\u{1F516}")
        case .heart: ("Heart", "\u{1F499}")
        case .bolt: ("Lightning", "\u{26A1}")
        case .triangle: ("Triangle", "\u{1F53A}")
        case .asterisk: ("Asterisk", "\u{2733}\u{FE0F}")
        case .bell: ("Bell", "\u{1F514}")
        case .lightbulb: ("Lightbulb", "\u{1F4A1}")
        case .chat: ("Chat", "\u{1F4AC}")
        case .people: ("People", "\u{1F465}")
        case .tools: ("Tools", "\u{1F6E0}\u{FE0F}")
        case .egg: ("Egg", "\u{1F95A}")
        case .circle: ("Circle", "\u{1F535}")
        case .moon: ("Moon", "\u{1F319}")
        case .planet: ("Planet", "\u{1FA90}")
        case .leaf: ("Leaf", "\u{1F343}")
        case .cloud: ("Cloud", "\u{2601}\u{FE0F}")
        case .paw: ("Paw", "\u{1F43E}")
        case .cutlery: ("Cutlery", "\u{1F374}")
        case .airplane: ("Airplane", "\u{2708}\u{FE0F}")
        case .music: ("Music", "\u{1F3B5}")
        case .video: ("Video", "\u{1F3A5}")
        case .code: ("Code", "\u{1F4BB}")
        case .skull: ("Skull", "\u{1F480}")
        }
    }

    /// Change Icon ▸ in a folder's menu, `current` ticked; Remove Icon first where there is one.
    static func menu(current: String) -> [SidebarMenu.Row] {
        let remove = current.isEmpty ? [] : [SidebarMenu.Row("folderIcon:", "Remove Icon"), .line]
        return [SidebarMenu.Row(">", "Change Icon")] + remove + FolderSymbol.allCases.map {
            let look = look($0)
            return SidebarMenu.Row("folderIcon:" + $0.rawValue, look.emoji + "  " + look.title, checked: $0.rawValue == current)
        } + [SidebarMenu.Row("<", "")]
    }

    /// "folder<TAB>symbol<TAB>emoji" lines, for the folders that have one.
    static func lines(_ document: SidebarDocument) -> String {
        document.items.compactMap { item in
            guard item.isFolder, let symbol = item.folderSymbol else { return nil }
            return "\(item.id.uuidString)\t\(symbol.rawValue)\t\(look(symbol).emoji)"
        }.joined(separator: "\n")
    }

    /// The document with the folder's icon, none for "". Nil when it isn't there or the symbol isn't one.
    static func setting(_ symbol: String, folder: UUID, in document: SidebarDocument) -> SidebarDocument? {
        let picked = FolderSymbol(rawValue: symbol)
        guard picked != nil || symbol.isEmpty, let at = document.items.firstIndex(where: { $0.id == folder && $0.isFolder }) else { return nil }
        var d = document
        d.items[at].folderSymbol = picked
        return d
    }
}

@_cdecl("argo_core_sidebar_folder_icons")
public func argo_core_sidebar_folder_icons(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(FolderIcons.lines(document(json)))
}

@_cdecl("argo_core_sidebar_set_folder_icon")
public func argo_core_sidebar_set_folder_icon(_ json: UnsafePointer<CChar>?, _ folder: UnsafePointer<CChar>?,
                                              _ symbol: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let id = UUID(uuidString: string(folder)) else { return returned("") }
    return FolderIcons.setting(string(symbol), folder: id, in: document(json)).map(encoded) ?? returned("")
}
