import ArgoCore
import Testing

struct CaptureMenuLayoutTests {
    @Test func availableActions() {
        let actions = CaptureMenuLayout.sections().map { $0.map(\.item) }
        #expect(actions == [[.copy, .save, .message], [.retake]])
        #expect(CaptureMenuLayout.sections(filter: "easel").isEmpty)
    }

    @Test func filterMatchesLabelsWithoutCaseOrOuterSpaces() {
        let saves = CaptureMenuLayout.sections(filter: " SaV ")
        #expect(saves.map { $0.map(\.title) } == [["Save..."]])
        #expect(CaptureMenuLayout.defaultRow(saves, filter: "SaV")?.item == .save)
        let matching = CaptureMenuLayout.sections(filter: "E").map { $0.map(\.item) }
        #expect(matching == [[.save, .message], [.retake]])
        #expect(CaptureMenuLayout.defaultRow(CaptureMenuLayout.sections(), filter: " ") == nil)
        #expect(CaptureMenuLayout.defaultRow([], filter: "easel") == nil)
    }

    @Test func keyboardEditingLeavesImageCopyAndSaveAvailable() {
        for key in ["a", "v", "x", "z", "Z"] { #expect(CaptureMenuLayout.fieldKeeps(commandKey: key)) }
        for key in ["c", "s", "w", "t", "l"] { #expect(!CaptureMenuLayout.fieldKeeps(commandKey: key)) }
    }

    @Test func heightFollowsFilteredActionsAndSectionDividers() {
        #expect(CaptureMenuLayout.height(CaptureMenuLayout.sections()) == 224)
        #expect(CaptureMenuLayout.height(CaptureMenuLayout.sections(filter: "copy")) == 95)
        #expect(CaptureMenuLayout.height([]) == 55)
    }
}
