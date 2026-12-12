import ArgoCore
import Foundation

/// The sign-in guard's password reuse check on Windows (the Mac's SignInGuard with ArgoCore's PasswordReuse): a
/// password typed on a site the person knows (one the shield leaves open, SiteShieldLog) is kept as a salted
/// PBKDF2 hash with that site, never as the password; the same password typed on another site brings a sheet saying
/// where it is used. The hashes are password-checks.json in the data folder, as on the Mac: they stay on this PC,
/// and clearing all history deletes them.
///
/// The shell calls `typed` off its UI thread, as the Mac does: each record costs one PBKDF2 run.
public enum PasswordChecks {
    /// The most records kept, as the Mac keeps.
    public static let maxRecords = 200

    nonisolated(unsafe) static var records: [PasswordReuse.Record] = []
    static let lock = NSLock()

    /// Replaces what's held with password-checks.json's text; none (or an unreadable file) is no records.
    public static func load(_ json: String?) {
        let read = json.flatMap { try? JSONDecoder().decode([PasswordReuse.Record].self, from: Data($0.utf8)) } ?? []
        lock.withLock { records = read }
    }

    /// A password typed on `url`: on a familiar site (`familiar`: the shield leaves it open, as the shell asked on
    /// its UI thread) "saved" when its hash was kept (the shell writes `json()`); elsewhere
    /// "reuse\t<other site>\t<title>\t<words>\t<ok>" when it's one saved for another site; else "".
    public static func typed(url: String, password: String, familiar: Bool) -> String {
        guard password.count >= 8, url.hasPrefix("http"), let host = URL(string: url)?.host?.lowercased() else { return "" }
        let site = SiteKey.site(ofHost: host)
        if familiar {
            let record = PasswordReuse.makeRecord(password: password, site: site, salt: PasswordReuse.newSalt())
            lock.withLock {
                records.removeAll { $0.site == record.site }
                records.append(record)
                if records.count > maxRecords { records.removeFirst(records.count - maxRecords) }
            }
            return "saved"
        }
        let held = lock.withLock { records }
        guard let other = PasswordReuse.check(typed: password, onSite: site, records: held) else { return "" }
        let message = LookalikeGuard.reuseMessage(host: host, otherSite: other)
        return ["reuse", other, message.title, message.detail, message.ok].joined(separator: "\t")
    }

    /// What password-checks.json holds, as the Mac writes it.
    public static func json() -> String {
        let held = lock.withLock { records }
        guard let data = try? JSONEncoder().encode(held) else { return "[]" }
        return String(decoding: data, as: UTF8.self)
    }

    /// All history cleared: the hashes go too.
    public static func clear() {
        lock.withLock { records = [] }
    }
}

/// The password reuse check (ABI 55): password-checks.json's text (NULL: none).
@_cdecl("argo_core_password_load")
public func argo_core_password_load(_ json: UnsafePointer<CChar>?) {
    PasswordChecks.load(json.map { String(cString: $0) })
}

/// A password typed on `url`, as PasswordChecks.typed answers. Safe off the UI thread.
@_cdecl("argo_core_password_typed")
public func argo_core_password_typed(_ url: UnsafePointer<CChar>?, _ password: UnsafePointer<CChar>?,
                                     _ familiar: Int32) -> UnsafeMutablePointer<CChar> {
    returned(PasswordChecks.typed(url: string(url), password: string(password), familiar: familiar != 0))
}

@_cdecl("argo_core_password_json")
public func argo_core_password_json() -> UnsafeMutablePointer<CChar> {
    returned(PasswordChecks.json())
}

/// The watch for Argo's own world of every web page (LookalikeGuard.passwordWatchExpression): it settles with
/// "typed:<password>" when a password field of 8 or more characters loses focus, and, when `watchFocus` is set (a
/// lookalike page), with "focus" when one takes focus. The shell sets it again after each answer.
@_cdecl("argo_core_password_watch")
public func argo_core_password_watch(_ watchFocus: Int32) -> UnsafeMutablePointer<CChar> {
    returned(LookalikeGuard.passwordWatchExpression(watchFocus: watchFocus != 0))
}

@_cdecl("argo_core_password_clear")
public func argo_core_password_clear() {
    PasswordChecks.clear()
}
