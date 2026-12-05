#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif
import Foundation
import Testing
@testable import ArgoCore

struct PageLensGeometryTests {
    @Test func apertureTracksThePointerAndClampsToThePage() {
        let page = CGRect(x: 0, y: 0, width: 800, height: 600)
        let lens = PageLensGeometry.lens(at: CGPoint(x: 400, y: 300), in: page)
        #expect(lens == CGRect(x: 288, y: 248, width: 224, height: 104))
        let sample = PageLensGeometry.sample(for: lens, in: page)
        #expect(sample == CGRect(x: 256, y: 216, width: 288, height: 168))
        #expect(sample.contains(PageLensGeometry.aperture(for: lens, zoom: PageLensGeometry.magnification)))
        let edge = PageLensGeometry.lens(at: CGPoint(x: -100, y: 1000), in: page)
        #expect(edge.minX == 0 && edge.maxY == page.maxY)
        #expect(page.contains(PageLensGeometry.sample(for: edge, in: page)))
        let small = CGRect(x: 0, y: 0, width: 60, height: 40)
        #expect(PageLensGeometry.lens(at: .zero, in: small) == small)
    }

    @Test func chromiumClipUsesScrolledDocumentCoordinatesAndPixelDensity() {
        let css = CGRect(x: 40, y: 200, width: 400, height: 300)
        let page = CGSize(width: 800, height: 600)
        let sample = CGRect(x: 100, y: 60, width: 160, height: 100)
        #expect(PageLensGeometry.clip(sample: sample, page: page, cssViewport: css, deviceScale: 4, backingScale: 2)
                == ["x": 90, "y": 230, "width": 80, "height": 50, "scale": 1.75])
        #expect(PageLensGeometry.clip(sample: sample.offsetBy(dx: 799, dy: 0), page: page, cssViewport: css, deviceScale: 2, backingScale: 2) == nil)
        #expect(PageLensGeometry.clip(sample: sample, page: page, cssViewport: .zero, deviceScale: 2, backingScale: 2) == nil)
    }
}
