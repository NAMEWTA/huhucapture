#pragma once

#include "platform/windows/update/PortableUpdate.h"

#include <QByteArray>
#include <QString>
#include <atomic>
#include <memory>

namespace HuhuCapture::Updates {
struct PreparedPortable {
    Platform::PortableUpdate::fs::path workspace;
    Platform::PortableUpdate::Handle lock;
};

std::shared_ptr<PreparedPortable> preparePortableUpdate(const QString& executable, const QString& portableDirectory,
    const QString& zip, const QByteArray& zipSha256, quint64 zipSize, const QString& targetVersion,
    const QByteArray& oldBuildInfo, const QByteArray& newBuildInfo, const std::atomic_bool& cancelled);
Platform::PortableUpdate::Handle handOffPortableUpdate(const PreparedPortable& plan);

// Pins the executable against replacement for the lifetime of this instance.
// If launched by the assistant, the returned receipt is signaled only once
// the expected main instance reports that it has finished startup.
class PortableStartup {
public:
    void begin(const QString& version, const QString& portableDirectory, const QString& readyArgument);
    void ready();
    bool awaitingReceipt() const noexcept { return bool(receipt_); }

private:
    Platform::PortableUpdate::fs::path workspace_;
    Platform::PortableUpdate::Handle executable_, receipt_;
};
} // namespace HuhuCapture::Updates
