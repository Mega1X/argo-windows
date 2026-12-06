import ArgoCore
import Testing

struct AppIconBundleTests {
    /// GitHub #724: a picked icon on Argo.app (Finder's `Icon\r` file and its com.apple.FinderInfo flag) breaks the
    /// app's signature: `codesign --strict` refuses the attribute, and lsd kept registering the app launch-disabled
    /// with trustd busy. The app never puts an icon on itself, whatever is picked; the Dock tile (applicationIconImage
    /// and the ArgoDockTile plug-in) shows the pick.
    @Test(.bug(id: 724)) func theAppNeverPutsAnIconOnItself() {
        #expect(AppIconBundle.change(bundleHasFinderIcon: false) == .none)
    }

    /// One that 0.1.54 or 0.1.55 put there comes off at the next launch or pick, so the signature holds again.
    @Test(.bug(id: 724)) func anIconAnEarlierArgoPutOnTheAppComesOff() {
        #expect(AppIconBundle.change(bundleHasFinderIcon: true) == .takeOff)
    }

    /// `codesign --strict` refuses a com.apple.FinderInfo attribute on the bundle whatever it holds, and the
    /// `Icon\r` file is outside the sealed Contents: either counts as an icon on the app.
    @Test(.bug(id: 724)) func anythingOfAFinderIconCounts() {
        #expect(!AppIconBundle.hasFinderIcon(finderInfo: nil, iconFile: false))
        #expect(AppIconBundle.hasFinderIcon(finderInfo: [UInt8](repeating: 0, count: 32), iconFile: false))
        #expect(AppIconBundle.hasFinderIcon(finderInfo: nil, iconFile: true))
    }

    /// Finder's custom icon flag (kHasCustomIcon, 0x0400) is in the finder flags, bytes 8-9 of the
    /// com.apple.FinderInfo attribute, big-endian.
    @Test func findersCustomIconFlag() {
        var info = [UInt8](repeating: 0, count: 32)
        #expect(!AppIconBundle.hasCustomIcon(finderInfo: info))
        info[8] = 0x04
        #expect(AppIconBundle.hasCustomIcon(finderInfo: info))
        info[8] = 0x00
        info[9] = 0x04
        #expect(!AppIconBundle.hasCustomIcon(finderInfo: info))
        #expect(!AppIconBundle.hasCustomIcon(finderInfo: []))
        #expect(!AppIconBundle.hasCustomIcon(finderInfo: [0, 0, 0, 0, 0, 0, 0, 0, 0x04]))
    }

    /// GitHub #739: the Argo icon, the bundle's own, is left to the Dock, which draws it in the icon style picked in
    /// System Settings ▸ Appearance (Default, Dark, Clear, Tinted), as it does every app's. A picture the app hands
    /// the Dock is drawn as it is, so from 0.1.55, which gave the Dock the Argo icon's picture, Argo's icon stayed light in
    /// a dark Dock. A pick is still given to the Dock: it isn't the bundle's icon, so only the app can show it.
    @Test(.bug(id: 739)) func theArgoIconIsLeftToTheDockSoItFollowsTheIconStyle() {
        #expect(AppIconBundle.dockImage(picked: "argo", defaultID: "argo", bundleIconStale: false) == nil)
        #expect(AppIconBundle.dockImage(picked: "aegean", defaultID: "argo", bundleIconStale: false) == "aegean")
        #expect(AppIconBundle.dockImage(picked: "custom", defaultID: "argo", bundleIconStale: false) == "custom")
    }

    /// The one case the Dock is given the Argo icon's picture: this launch found a Finder icon an earlier Argo put on
    /// Argo.app (0.1.54, 0.1.55; #724). The Dock's cache of the bundle's icon can then still be the icon picked
    /// before, so the Argo icon picked after another pick kept that pick (23 Nov 2026), until the next launch.
    @Test(.bug(id: 739)) func theArgoIconIsGivenToTheDockWhileItsCacheMayBeStale() {
        #expect(AppIconBundle.dockImage(picked: "argo", defaultID: "argo", bundleIconStale: true) == "argo")
        #expect(AppIconBundle.dockImage(picked: "aegean", defaultID: "argo", bundleIconStale: true) == "aegean")
    }

    /// Setting applicationIconImage, even to nil, hands the Dock a picture of the bundle's icon, drawn outside the
    /// icon style: a launch with the Argo icon never touches it, and picking the Argo icon after a pick takes the pick back.
    @Test(.bug(id: 739)) func aLaunchWithTheArgoIconLeavesTheApplicationIconAlone() {
        #expect(!AppIconBundle.setsApplicationIcon(giving: false, gaveBefore: false))
        #expect(AppIconBundle.setsApplicationIcon(giving: true, gaveBefore: false))
        #expect(AppIconBundle.setsApplicationIcon(giving: false, gaveBefore: true))
    }
}
