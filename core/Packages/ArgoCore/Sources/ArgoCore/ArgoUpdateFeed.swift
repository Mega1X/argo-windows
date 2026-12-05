import Foundation

/// The Argo updater reads its trust policy from the signed application bundle.
public enum ArgoUpdateFeed {
    public static func configured(in info: [String: Any], fixture: Bool) -> String? {
        guard !fixture, info["CFBundleIdentifier"] as? String == "com.argobrowser.Argo",
              info["ArgoChromiumLocalBuild"] as? Bool == true,
              info["SURequireSignedFeed"] as? Bool == true,
              info["SUVerifyUpdateBeforeExtraction"] as? Bool == true,
              info["SUSignedFeedFailureExpirationInterval"] as? Int == 0,
              let key = info["SUPublicEDKey"] as? String, Data(base64Encoded: key)?.count == 32,
              let feed = info["SUFeedURL"] as? String, let url = URLComponents(string: feed),
              url.scheme == "https", url.host?.isEmpty == false, url.user == nil, url.password == nil,
              url.query == nil, url.fragment == nil else { return nil }
        return feed
    }
}
