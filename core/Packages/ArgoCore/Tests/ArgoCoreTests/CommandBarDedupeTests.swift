import ArgoCore
import Testing

/// The command bar lists a page once, and an open tab keeps its row.
struct CommandBarDedupeTests {
    typealias Row = CommandBarDedupe.Row

    @Test func comparableAddress() {
        #expect(CommandBarDedupe.comparableURL("https://www.semrush.com/projects/") == "https://semrush.com/projects")
        #expect(CommandBarDedupe.comparableURL("https://semrush.com/projects") == "https://semrush.com/projects")
        #expect(CommandBarDedupe.comparableURL("https://YouTube.com") == "https://youtube.com")
        #expect(CommandBarDedupe.comparableURL("https://www.youtube.com/") == "https://youtube.com")
        #expect(CommandBarDedupe.comparableURL("https://www.youtube.com/watch?v=x") == "https://youtube.com/watch?v=x")
    }

    /// Arc 1.171: "semrush" completes to semrush.com/projects, "umami" to umami.kildahl.dk/dashboard.
    @Test func completionAddress() {
        #expect(CommandBarDedupe.completionAddress("https://www.semrush.com/projects/") == "semrush.com/projects")
        #expect(CommandBarDedupe.completionAddress("https://umami.kildahl.dk/dashboard") == "umami.kildahl.dk/dashboard")
        #expect(CommandBarDedupe.completionAddress("https://youtube.com") == "youtube.com")
    }

    /// YouTube pages share titles, so they also match by host and title.
    @Test func keys() {
        #expect(CommandBarDedupe.keys(id: "hist:x", url: "https://www.youtube.com/?app=desktop", title: "YouTube")
                == ["https://youtube.com?app=desktop", "www.youtube.com|youtube"])
        #expect(CommandBarDedupe.keys(id: "hist:y", url: "https://example.com/a/", title: "A") == ["https://example.com/a"])
        #expect(CommandBarDedupe.keys(id: "cmd:settings", url: nil, title: "Settings") == ["cmd:settings"])
    }

    /// X, 1 Nov 2026: "YouTube" history (many visits) outscored the pinned YouTube tab and took
    /// its row; Return then opened a new tab. The tab keeps the row, at the history's score.
    @Test func openTabWinsItsPage() {
        let tab = CommandBarDedupe.keys(id: "tab:1", url: "https://youtube.com", title: "YouTube")
        let history = CommandBarDedupe.keys(id: "hist:1", url: "https://www.youtube.com/", title: "YouTube")
        let rows = [Row(keys: history, score: 128, isOpenTab: false),
                    Row(keys: ["https://youtube.com/feed"], score: 72, isOpenTab: false),
                    Row(keys: tab, score: 100, isOpenTab: true)]
        let kept = CommandBarDedupe.kept(rows)
        #expect(kept.map(\.index) == [2, 1])
        #expect(kept.map(\.score) == [128, 72])
    }

    /// Arc 1.171 hid both address variants of the pinned Semrush tab's page and kept another page.
    @Test func addressVariantsFoldIntoTheTab() {
        func row(_ url: String, _ title: String, _ score: Double, tab: Bool = false) -> Row {
            Row(keys: CommandBarDedupe.keys(id: url, url: url, title: title), score: score, isOpenTab: tab)
        }
        let rows = [row("https://semrush.com/projects/", "Semrush nowww variant", 110),
                    row("https://www.semrush.com/projects", "Semrush noslash variant", 105),
                    row("https://www.semrush.com/analytics/", "Semrush analytics control", 90),
                    row("https://www.semrush.com/projects/", "Semrush", 100, tab: true)]
        #expect(CommandBarDedupe.kept(rows).map(\.index) == [3, 2])
    }

    /// Without an open tab the best row stays; of two open tabs, the better one.
    @Test func bestRowOtherwise() {
        let history = [Row(keys: ["a"], score: 60, isOpenTab: false), Row(keys: ["a"], score: 80, isOpenTab: false)]
        #expect(CommandBarDedupe.kept(history).map(\.index) == [1])
        let tabs = [Row(keys: ["a"], score: 90, isOpenTab: true), Row(keys: ["a"], score: 95, isOpenTab: true), Row(keys: ["a"], score: 99, isOpenTab: false)]
        #expect(CommandBarDedupe.kept(tabs).map(\.index) == [1])
        #expect(CommandBarDedupe.kept(tabs).map(\.score) == [99])
    }

    /// A row sharing one key with each of two others joins them into one page.
    @Test func sharedKeysChain() {
        let rows = [Row(keys: ["p1", "t"], score: 50, isOpenTab: false), Row(keys: ["p2"], score: 60, isOpenTab: true),
                    Row(keys: ["p2", "t"], score: 40, isOpenTab: false)]
        #expect(CommandBarDedupe.kept(rows).map(\.index) == [1])
    }

    /// Different pages all stay, best first; equal scores keep their order.
    @Test func distinctRowsStayInScoreOrder() {
        let rows = [Row(keys: ["a"], score: 50, isOpenTab: false), Row(keys: ["b"], score: 70, isOpenTab: true), Row(keys: ["c"], score: 50, isOpenTab: false)]
        #expect(CommandBarDedupe.kept(rows).map(\.index) == [1, 0, 2])
        #expect(CommandBarDedupe.kept([]).isEmpty)
    }

    /// The history rows begin two distinct groups. Only a matching bridge can join them.
    /// The later, stronger open tab then wins even after an earlier, weaker tab inherited
    /// a boosted history score. The group still occupies its first member's place on a tie.
    @Test func lateRepresentativeKeepsGroupPlaceAndLearnedScore() {
        let rows = candidates
        let all = result(rows)
        #expect(all == [Kept(index: 5, score: 56), Kept(index: 1, score: 56), Kept(index: 3, score: 56)])

        let learned = result(rows, learnedURL: rows[0].url)
        #expect(learned == [Kept(index: 5, score: 192), Kept(index: 1, score: 56), Kept(index: 3, score: 56)])

        // With the bridge absent the two open tabs represent different pages again.
        let sparse = result([rows[0], rows[2], rows[4], rows[5]])
        #expect(sparse == [Kept(index: 3, score: 56), Kept(index: 2, score: 42)])
    }

    /// Every subset is a possible keystroke's scored rows, including sparse matches.
    /// Reuse the same addresses across cases to catch stale per-query grouping.
    @Test func matchesReferenceAcrossQuerySubsets() {
        let all = candidates
        for mask in 0..<(1 << all.count) {
            let matched = all.indices.filter { mask & (1 << $0) != 0 }.map { all[$0] }
            for learnedURL in [nil, all[0].url, all[4].url] {
                let input = matched.map { $0.row(learnedURL: learnedURL) }
                let actual = CommandBarDedupe.kept(input).map { Kept(index: $0.index, score: $0.score) }
                #expect(actual == reference(input), "Match mask \(mask), learned \(learnedURL ?? "none")")
            }
        }
    }

    private struct Kept: Equatable {
        let index: Int
        let score: Double
    }

    private struct Candidate {
        let url: String?
        let title: String
        let score: Double
        var open = false

        func row(learnedURL: String?) -> Row {
            let keys = CommandBarDedupe.keys(id: title, url: url, title: title)
            let bonus: Double = learnedURL != nil && learnedURL == url ? 150 : 0
            return Row(keys: keys, score: score + bonus, isOpenTab: open)
        }
    }

    private var candidates: [Candidate] {
        [
            Candidate(url: "https://github.com/組/一/", title: "Crème", score: 42),
            Candidate(url: nil, title: "Archive tabs", score: 56),
            Candidate(url: "https://github.com/第二", title: "東京", score: 56),
            Candidate(url: "https://example.test/الأخبار", title: "الأخبار", score: 56),
            Candidate(url: "https://github.com/第三", title: "CRÈME", score: 4, open: true),
            Candidate(url: "https://github.com/第二/", title: "Résumé", score: 37, open: true),
            Candidate(url: "https://github.com/組/一", title: "東京", score: 11),
            Candidate(url: "https://github.com/第四", title: "résumé", score: 37, open: true),
        ]
    }

    private func result(_ candidates: [Candidate], learnedURL: String? = nil) -> [Kept] {
        CommandBarDedupe.kept(candidates.map { $0.row(learnedURL: learnedURL) })
            .map { Kept(index: $0.index, score: $0.score) }
    }

    /// Walk the graph directly: no key index, union-find, or production ranking code.
    private func reference(_ rows: [Row]) -> [Kept] {
        let keys = rows.map { Set($0.keys) }
        var visited = Set<Int>()
        var groups: [(first: Int, kept: Kept)] = []
        for seed in rows.indices where !visited.contains(seed) {
            var members = [seed]
            visited.insert(seed)
            var cursor = 0
            while cursor < members.count {
                let here = members[cursor]
                for other in rows.indices where !visited.contains(other) && !keys[here].isDisjoint(with: keys[other]) {
                    members.append(other)
                    visited.insert(other)
                }
                cursor += 1
            }
            let open = members.filter { rows[$0].isOpenTab }
            let eligible = open.isEmpty ? members : open
            let winner = eligible.min { left, right in
                rows[left].score == rows[right].score ? left < right : rows[left].score > rows[right].score
            }!
            let maximum = members.map { rows[$0].score }.max()!
            groups.append((seed, Kept(index: winner, score: maximum)))
        }
        return groups.sorted { left, right in
            left.kept.score == right.kept.score ? left.first < right.first : left.kept.score > right.kept.score
        }.map(\.kept)
    }
}
