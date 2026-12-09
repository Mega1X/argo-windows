import ArgoCore
import Foundation

/// Picture in Picture and Pause All Media, the Mac's View ▸ Picture in Picture and the bar's Pause All Media.
///
/// Picture in Picture asks the shown page with the Mac's own expression (PictureInPictureRequest, for a Chromium page,
/// the user's ask): the playing video, else the largest, which a page made with `disablePictureInPicture` never is.
///
/// Pause All Media pauses what plays in every page Argo has loaded, in every window and space, and never plays
/// anything (MediaPause). The Mac's engine asks the page's media session first and every frame after (Cra.pauseMedia);
/// CEF has neither, so on Windows the page's media elements are paused, open shadow roots and same-origin frames
/// included, and each page answers "paused resisted" as the Mac's frames do. The toast is the Mac's (Report.toast).
public enum MediaCommands {
    public static var pictureInPictureScript: String {
        PictureInPictureRequest.script(engine: .chromium, automatic: false, request: true)
    }

    /// The log's line for the page's answer (nil: none came), empty when the video went out.
    public static func pictureInPictureNote(_ answer: String?) -> String {
        let a = PictureInPictureRequest.Answer(answer)
        return PictureInPictureRequest.logLine(a, automatic: false) ?? (a == .entered ? "" : "has a video")
    }

    /// Cra.pauseMedia's frame script, for the page's own documents: [paused, resisted].
    public static let pauseScript = """
    (() => {
      let paused = 0, resisted = 0;
      const visit = root => {
        for (const el of root.querySelectorAll('*')) {
          if (el instanceof HTMLMediaElement && !el.paused && !el.ended) {
            el.pause();
            if (el.paused) paused++; else resisted++;
          }
          if (el.shadowRoot) visit(el.shadowRoot);
          if (el.tagName === 'IFRAME' || el.tagName === 'FRAME') {
            try { if (el.contentDocument) visit(el.contentDocument); } catch (e) {}
          }
        }
      };
      visit(document);
      return [paused, resisted];
    })()
    """

    /// The pages' answers, one a line: "paused\tresisted", or anything else for a page that didn't answer.
    public static func report(_ answers: String) -> MediaPause.Report<Int> {
        var report = MediaPause.Report<Int>()
        for (n, line) in answers.split(separator: "\n", omittingEmptySubsequences: false).enumerated() {
            let parts = line.split(separator: "\t").compactMap { Int($0) }
            let answer = parts.count == 2 ? MediaPause.EngineAnswer(paused: parts[0], resisted: parts[1]) : nil
            report.add(n, MediaPause.outcome(answer: answer, playingBefore: false, playingAfter: false))
        }
        return report
    }
}

/// Picture in Picture (ABI 39): the expression the shown page runs as the user's gesture.
@_cdecl("argo_core_picture_in_picture_script")
public func argo_core_picture_in_picture_script() -> UnsafeMutablePointer<CChar> {
    returned(MediaCommands.pictureInPictureScript)
}

/// Picture in Picture (ABI 39): the log's line for the page's answer (NULL: none), empty when the video went out.
@_cdecl("argo_core_picture_in_picture_note")
public func argo_core_picture_in_picture_note(_ answer: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(MediaCommands.pictureInPictureNote(answer.map { String(cString: $0) }))
}

/// Pause All Media (ABI 39): what each page runs.
@_cdecl("argo_core_pause_media_script")
public func argo_core_pause_media_script() -> UnsafeMutablePointer<CChar> {
    returned(MediaCommands.pauseScript)
}

/// Pause All Media (ABI 39): the toast for the pages' answers, a line each.
@_cdecl("argo_core_pause_media_toast")
public func argo_core_pause_media_toast(_ answers: UnsafePointer<CChar>?) -> UnsafeMutablePointer<CChar> {
    returned(MediaCommands.report(string(answers)).toast)
}
