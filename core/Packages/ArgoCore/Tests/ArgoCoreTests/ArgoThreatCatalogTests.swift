import Foundation
import Testing
@testable import ArgoCore

@Test func privateThreatGuardReadsOnlyWebHostBoundaries() throws {
    let input = #"{"sources":[{"category":"phishing","source":"Synthetic list","reportURL":"https://example.org/report","domains":["listed.example.org"]}],"selfTests":{"malware":"argo-malware-check.localhost"}}"#
    let list = try JSONDecoder().decode(ArgoThreatCatalog.self, from: Data(input.utf8))
    let match = list.match("https://name:secret@SUB.LISTED.EXAMPLE.ORG.:444/a/private/path?secret=yes")
    #expect(match?.hostname == "sub.listed.example.org")
    #expect(match?.category == "phishing")
    #expect(match?.reportURL?.absoluteString == "https://example.org/report")
    #expect(list.match("http://argo-malware-check.localhost/")?.selfTest == true)
    #expect(list.match("https://safe.example.org/?next=listed.example.org") == nil)
    #expect(list.match("https://unlisted.example.org/") == nil)
    #expect(list.match("file://listed.example.org/a") == nil)
}
