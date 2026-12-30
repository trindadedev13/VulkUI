// SPDX-License-Identifier: GPL-3.0-only
// The number of the window of the gallery in macOS, for screencapture -l.
import CoreGraphics

let all = CGWindowListCopyWindowInfo([.optionOnScreenOnly, .excludeDesktopElements],
                                     kCGNullWindowID) as! [[String: Any]]
for window in all where window[kCGWindowOwnerName as String] as? String == "gallery" {
    print(window[kCGWindowNumber as String]!)
    break
}
