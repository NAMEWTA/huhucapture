#pragma once

#include "services/desktop/DesktopResult.h"
#include <QByteArray>
#include <QUrl>
#include <optional>

Q_FORWARD_DECLARE_OBJC_CLASS(NSPasteboard);

namespace HuhuCapture::Platform::MacOS {

// Publish one owned representation. Files are stable archive paths, never
// promises or temporary files whose lifetime ends when the process exits.
Desktop::Failure publishClipboard(const QByteArray& png, const QUrl& file,
                                  const std::optional<QString>& text, NSPasteboard* destination = nullptr);

} // namespace HuhuCapture::Platform::MacOS
