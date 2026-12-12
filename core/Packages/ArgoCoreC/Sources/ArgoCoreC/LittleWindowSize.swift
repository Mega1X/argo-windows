import Foundation

/// The size a Little Window was left at, kept as the Mac keeps it: windows.json's `littleWindowSize`, in
/// NSStringFromSize's form ("{1400, 900}"). The Mac's old default, which every resize used to save, was never the
/// person's choice and reads as none (LittleMetrics.legacyDefaultSize); a size under the smallest is made the smallest.
public enum LittleWindowSize {
    public static let minimum = (width: 480, height: 360)
    static let legacyDefault = (width: 1000, height: 700)

    /// The kept size, or nil for none.
    public static func size(_ json: String?) -> (width: Int, height: Int)? {
        guard let json, let data = json.data(using: .utf8),
              let object = try? JSONSerialization.jsonObject(with: data) as? [String: Any],
              let text = object["littleWindowSize"] as? String, let size = parse(text) else { return nil }
        if size.width == legacyDefault.width && size.height == legacyDefault.height { return nil }
        return (max(minimum.width, size.width), max(minimum.height, size.height))
    }

    /// NSSizeFromString's two numbers, rounded: "{1400, 900}" or "{1400.5,900}".
    static func parse(_ text: String) -> (width: Int, height: Int)? {
        let inner = text.trimmingCharacters(in: CharacterSet(charactersIn: "{} \t\n"))
        let parts = inner.split(separator: ",").map { $0.trimmingCharacters(in: .whitespaces) }
        guard parts.count == 2, let w = Double(parts[0]), let h = Double(parts[1]), w.isFinite, h.isFinite, w > 0, h > 0
        else { return nil }
        return (Int(w.rounded()), Int(h.rounded()))
    }

    /// `json` (nil: none yet) with `littleWindowSize` set, every other key kept.
    public static func setting(width: Int, height: Int, in json: String?) -> String {
        var object: [String: Any] = [:]
        if let json, let data = json.data(using: .utf8),
           let read = try? JSONSerialization.jsonObject(with: data) as? [String: Any] {
            object = read
        }
        object["littleWindowSize"] = "{\(width), \(height)}"
        guard let data = try? JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys]) else {
            return json ?? "{}"
        }
        return String(decoding: data, as: UTF8.self)
    }
}

/// Little Window's size (ABI 51): "width\theight" kept in windows.json, or "" for none.
@_cdecl("argo_core_windows_little_size")
public func argo_core_windows_little_size(_ json: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    guard let size = LittleWindowSize.size(json.map { String(cString: $0) }) else { return returned("") }
    return returned("\(size.width)\t\(size.height)")
}

@_cdecl("argo_core_windows_set_little_size")
public func argo_core_windows_set_little_size(_ json: UnsafePointer<CChar>?, _ width: Int32, _ height: Int32)
    -> UnsafeMutablePointer<CChar> {
    returned(LittleWindowSize.setting(width: Int(width), height: Int(height), in: json.map { String(cString: $0) }))
}
