import Foundation
import Testing

@testable import ArgoCoreC

/// Open Task Manager: the engine's tasks as the page's rows.
struct TaskManagerTests {
    func rows(_ lines: [String]) -> [String] {
        let p = argo_core_task_manager_rows(lines.joined(separator: "\n"))
        defer { argo_core_free(p) }
        return String(cString: p).components(separatedBy: "\n")
    }

    @Test func theBrowserFirstThenByMemory() {
        let out = rows(["7\t5\tTab: Example Domain\t1.25\t8\t52000000\t1",
                        "1\t1\tBrowser\t3\t8\t120000000\t1",
                        "4\t2\tGPU Process\t0\t8\t1500000000\t1",
                        "9\t4\tUtility: Network Service\t0.04\t8\t-1\t0",
                        "bad line"])
        #expect(out == ["4 processes, 1.7 GB",
                        "1\tBrowser\tBrowser\t120.0 MB\t3.0%\t0",
                        "4\tGPU\tGPU Process\t1.5 GB\t0.0%\t1",
                        "7\tPage\tExample Domain\t52.0 MB\t1.2%\t1",
                        "9\tUtility\tNetwork Service\t–\t0.0%\t0"])
    }

    @Test func nothingYet() {
        #expect(rows([]) == ["0 processes, 0.0 MB"])
        #expect(rows(["3\t5\tTab: \t0\t8\t1000\t1"]) == ["1 process, 0.0 MB", "3\tPage\tPage\t0.0 MB\t0.0%\t1"])
    }

    @Test func theBarOpensIt() {
        #expect(CommandBar.rows(for: "task manager", tabs: [], shown: nil, history: [], engine: .google).rows.first?.url == "taskManager")
    }
}
