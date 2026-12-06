import Foundation

extension ItemTable {
    /// Shortcuts 1–8 count sidebar rows. Shortcut 9 starts at the end and returns the last row.
    public func numberedTab(_ number: Int, in space: Space) -> UUID? {
        guard (1...9).contains(number) else { return nil }
        let last = number == 9
        var remaining = last ? 1 : number
        var ancestors = Set<UUID>()

        func visit(_ childIDs: [UUID]) -> UUID? {
            for offset in childIDs.indices {
                let index = last ? childIDs.count - 1 - offset : offset
                guard let child = self[childIDs[index]] else { continue }
                let target: UUID
                switch child.data {
                case .tab:
                    target = child.id
                case .split:
                    guard let pane = child.focusedPaneID else { continue }
                    target = pane
                case .folder:
                    guard ancestors.insert(child.id).inserted else { continue }
                    let found = visit(child.children)
                    ancestors.remove(child.id)
                    if let found { return found }
                    continue
                case .container:
                    continue
                }
                remaining -= 1
                if remaining == 0 { return target }
            }
            return nil
        }

        let roots = last ? [space.todayContainerID, space.pinnedContainerID, space.favoritesContainerID]
                         : [space.favoritesContainerID, space.pinnedContainerID, space.todayContainerID]
        for id in roots {
            if let root = self[id], let found = visit(root.children) { return found }
        }
        return nil
    }
}
