import ArgoCore
import Testing

struct BlockerAnswersTests {
    @Test func keepsTheCountsAndNeverTheAddresses() {
        let text = "allow=120 block=41 standin=3 hold=2 pageFilter=12 released=https://www.youtube.com/embed/x;https://maps.example/?q=1; lastHeld=https://cdn.example/a.js"
        let answers = BlockerAnswers(engine: text)
        #expect(answers == BlockerAnswers(blocked: 41, standIns: 3, held: 2, pagesFiltered: 12))
        #expect(answers.line == "since launch: 41 blocked, 3 stand-ins, 2 held, 12 pages filtered before drawing")
        #expect(!answers.line.contains("http") && !answers.line.contains("youtube"))
    }

    @Test func anOlderOrEmptyAnswerIsZero() {
        #expect(BlockerAnswers(engine: "") == BlockerAnswers())
        #expect(BlockerAnswers(engine: "-") == BlockerAnswers())
    }
}
