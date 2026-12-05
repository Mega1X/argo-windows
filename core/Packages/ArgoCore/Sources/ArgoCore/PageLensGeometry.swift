#if canImport(CoreGraphics)
import CoreGraphics
#else
import Foundation
#endif
import Foundation

/// Page-relative points measured from the top left, independent of Chromium zoom and screen scale.
public enum PageLensGeometry {
    public static let magnification: CGFloat = 1.75

    public static func lens(at point: CGPoint, in viewport: CGRect) -> CGRect {
        fit(center: point, size: CGSize(width: min(224, viewport.width), height: min(104, viewport.height)), in: viewport)
    }

    public static func sample(for lens: CGRect, in viewport: CGRect) -> CGRect {
        fit(center: CGPoint(x: lens.midX, y: lens.midY),
            size: CGSize(width: min(viewport.width, lens.width + 64), height: min(viewport.height, lens.height + 64)), in: viewport)
    }

    public static func aperture(for lens: CGRect, zoom: CGFloat) -> CGRect {
        lens.insetBy(dx: lens.width * (1 - 1 / zoom) / 2, dy: lens.height * (1 - 1 / zoom) / 2)
    }

    /// Page.captureScreenshot clips in document CSS coordinates. The returned image should hold
    /// one backing pixel per magnified point even when the page is scrolled or zoomed.
    public static func clip(sample: CGRect, page: CGSize, cssViewport: CGRect, deviceScale: CGFloat, backingScale: CGFloat) -> [String: CGFloat]? {
        guard page.width > 0, page.height > 0, !sample.isEmpty,
              CGRect(origin: .zero, size: page).contains(sample), deviceScale > 0, backingScale > 0,
              !cssViewport.isEmpty, [cssViewport.minX, cssViewport.minY, cssViewport.width, cssViewport.height, deviceScale, backingScale].allSatisfy(\.isFinite) else { return nil }
        let xScale = cssViewport.width / page.width, yScale = cssViewport.height / page.height
        guard (0.05...20).contains(xScale), (0.05...20).contains(yScale), (0.25...16).contains(deviceScale) else { return nil }
        return ["x": cssViewport.minX + sample.minX * xScale, "y": cssViewport.minY + sample.minY * yScale,
                "width": sample.width * xScale, "height": sample.height * yScale,
                "scale": min(4, backingScale * magnification / (deviceScale * max(xScale, yScale)))]
    }

    private static func fit(center: CGPoint, size: CGSize, in area: CGRect) -> CGRect {
        CGRect(x: min(max(area.minX, center.x - size.width / 2), area.maxX - size.width),
               y: min(max(area.minY, center.y - size.height / 2), area.maxY - size.height),
               width: size.width, height: size.height)
    }
}
