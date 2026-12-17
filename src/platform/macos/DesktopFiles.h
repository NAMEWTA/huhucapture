#pragma once

#include "services/desktop/DesktopResult.h"

namespace HuhuCapture::Platform::MacOS {

Desktop::Failure trashFile(const QString& path, QString& destination);
Desktop::Failure reveal(const QString& path, bool selectFile);

} // namespace HuhuCapture::Platform::MacOS
