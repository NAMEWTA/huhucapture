#include "services/update/PortableInstaller.h"

#include "core/UpdatePackageHeader.h"
#include "services/update/Installation.h"
#include "services/files/QtPaths.h"

#include <QCryptographicHash>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QtCore/private/qzipreader_p.h>
#include <algorithm>
#include <array>
#include <io.h>
#include <fcntl.h>
#include <stdexcept>

namespace HuhuCapture::Updates {
namespace {
namespace update = Platform::PortableUpdate;
using Files::nativePath;

update::Inventory portableFiles(const QByteArray& buildInfo)
{
    constexpr QStringView prefix = u"portable-zip/";
    update::Inventory result;
    const auto files = QJsonDocument::fromJson(buildInfo).object().value(QStringLiteral("files")).toArray();
    for (const auto& entry : files) {
        const auto object = entry.toObject();
        const auto path = object.value(QStringLiteral("path")).toString();
        if (!path.startsWith(prefix)) continue;
        const auto name = path.sliced(prefix.size()).toStdWString();
        const auto length = object.value(QStringLiteral("size")).toInteger(-1);
        if (length < 0 || !result.emplace(name, update::File{static_cast<quint64>(length),
                object.value(QStringLiteral("sha256")).toString().toStdString()}).second)
            throw std::runtime_error("Ambiguous Windows portable package inventory");
    }
    return update::parseInventory(update::serializeInventory(result));
}

void checkCancelled(const std::atomic_bool& flag)
{
    if (flag.load(std::memory_order_acquire)) throw std::runtime_error("Portable update cancelled");
}

void checkX64(const QByteArray& bytes)
{
    const auto header = [&](std::uint64_t offset, std::span<std::uint8_t> buffer) {
        if (offset > static_cast<std::uint64_t>(bytes.size()) || buffer.size() > bytes.size() - offset)
            return std::size_t{};
        std::copy_n(reinterpret_cast<const std::uint8_t*>(bytes.constData()) + offset, buffer.size(), buffer.data());
        return buffer.size();
    };
    if (!Core::updatePackageHeader(Core::UpdatePackageKind::WindowsInstaller,
            [&](std::uint64_t offset, std::span<std::uint8_t> buffer) {
                const auto length = header(offset, buffer);
                if (offset && (length != 26 || buffer[4] != 0x64 || buffer[5] != 0x86)) return std::size_t{};
                return length;
            }))
        throw std::runtime_error("Portable application or assistant is not an x64 PE executable");
}

void unpack(const update::fs::path& archive, const QByteArray& sha256, quint64 expectedSize, const QString& version,
    const update::Inventory& newFiles, const update::fs::path& workspace, std::span<const update::Change> plan,
    const std::atomic_bool& cancelled)
{
    const auto downloadPins = update::pinDirectory(archive.parent_path());
    auto locked = update::openFile(archive);
    HANDLE duplicate{};
    if (!DuplicateHandle(GetCurrentProcess(), locked.get(), GetCurrentProcess(), &duplicate, 0, FALSE, DUPLICATE_SAME_ACCESS))
        throw std::runtime_error("Retain the verified ZIP handle");
    const auto descriptor = _open_osfhandle(reinterpret_cast<intptr_t>(duplicate), _O_RDONLY | _O_BINARY);
    if (descriptor < 0) {
        CloseHandle(duplicate);
        throw std::runtime_error("Open the verified ZIP handle for reading");
    }
    QFile zip;
    if (!zip.open(descriptor, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        _close(descriptor);
        throw std::runtime_error("Read the verified ZIP");
    }

    if (zip.size() < 0 || static_cast<quint64>(zip.size()) != expectedSize)
        throw std::runtime_error("Downloaded ZIP length changed");
    QCryptographicHash archiveHash(QCryptographicHash::Sha256);
    while (!zip.atEnd()) {
        checkCancelled(cancelled);
        const auto chunk = zip.read(256 * 1024);
        if (chunk.isEmpty()) throw std::runtime_error("Read the complete verified portable ZIP");
        archiveHash.addData(chunk);
    }
    if (archiveHash.result().toHex() != sha256 || !zip.seek(0))
        throw std::runtime_error("Downloaded ZIP hash changed");

    // Use the locked Qt SDK's reader only on the authenticated ZIP. Paths
    // never pass to its extraction API or to the operating system unchecked.
    QZipReader reader(&zip);
    const auto members = reader.fileInfoList();
    if (reader.status() != QZipReader::NoError || members.size() != static_cast<qsizetype>(newFiles.size()))
        throw std::runtime_error("Portable ZIP differs from its file inventory");
    std::map<std::wstring, std::size_t, update::PathOrder> destinations;
    for (std::size_t index = 0; index < plan.size(); ++index)
        if (plan[index].newFile) destinations.emplace(plan[index].path, index);
    update::Inventory seen;
    for (const auto& member : members) {
        checkCancelled(cancelled);
        const auto name = member.filePath.toStdWString();
        const auto expected = newFiles.find(name);
        if (!member.isFile || member.isDir || member.isSymLink || !update::managedPath(name) ||
            expected == newFiles.end() || name != expected->first ||
            member.size != static_cast<qint64>(expected->second.bytes) || !seen.emplace(*expected).second)
            throw std::runtime_error("Unexpected or aliased member of portable ZIP");
        // Qt 6.12 enumerates UTF-8 filenames correctly but fileData compares
        // the raw header name using fromLocal8Bit even for those entries.
        // The package writer uses UTF-8 for every non-ASCII name.
        const auto lookup = QString::fromLocal8Bit(member.filePath.toUtf8());
        const auto bytes = reader.fileData(lookup);
        if (bytes.size() != member.size ||
            QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex().toStdString() != expected->second.sha256)
            throw std::runtime_error("Portable ZIP member differs from its SHA-256 inventory");
        if (name == update::executableName || name == update::assistantName) checkX64(bytes);
        if (name == L"installation.json") {
            const auto marker = QJsonDocument::fromJson(bytes).object();
            if (marker.value(QStringLiteral("version")).toString() != version ||
                marker.value(QStringLiteral("packageKind")).toString() != QStringLiteral("portable-zip") ||
                marker.value(QStringLiteral("platform")).toString() != QStringLiteral("windows") ||
                marker.value(QStringLiteral("architecture")).toString() != QStringLiteral("x64") ||
                marker.value(QStringLiteral("schemaVersion")).toInt() != 1 ||
                marker.value(QStringLiteral("product")).toString() != QStringLiteral("huhucapture"))
                throw std::runtime_error("The staged installation marker does not describe the offered portable package");
        }
        const auto destination = destinations.find(name);
        if (destination != destinations.end())
            update::writeNew(update::numberedFile(workspace, false, destination->second),
                std::string_view(bytes.constData(), static_cast<std::size_t>(bytes.size())));
    }
}

std::wstring handleArgument(HANDLE handle)
{
    return L" " + std::to_wstring(reinterpret_cast<std::uintptr_t>(handle));
}
} // namespace

std::shared_ptr<PreparedPortable> preparePortableUpdate(const QString& executable, const QString& portableDirectory,
    const QString& zip, const QByteArray& zipSha256, quint64 zipSize, const QString& targetVersion,
    const QByteArray& oldBuildInfo, const QByteArray& newBuildInfo, const std::atomic_bool& cancelled)
{
    const auto root = nativePath(executable).make_preferred().parent_path();
    if (nativePath(executable).filename() != update::executableName)
        throw std::runtime_error("Portable updates need the original huhucapture.exe name");
    const auto rootPins = update::pinDirectory(root);
    const auto workspace = root / update::workspaceName;
    if (!update::pathExists(workspace)) update::createWorkspace(workspace);
    const auto workspacePins = update::pinDirectory(workspace);
    update::checkWorkspace(workspace);
    const auto lockPath = workspace / update::lockName;
    if (!update::pathExists(lockPath)) {
        // An interrupted creation leaves an empty, private workspace. A
        // nonempty unclaimed directory may belong to the user.
        if (!update::fs::is_empty(workspace) && !update::pathExists(lockPath))
            throw std::runtime_error("The portable update workspace already contains unclaimed files");
        try { update::writeNew(lockPath, ""); }
        catch (const std::system_error& error) {
            if (error.code().value() != ERROR_FILE_EXISTS && error.code().value() != ERROR_ALREADY_EXISTS) throw;
        }
    }
    auto lock = update::openFile(lockPath, GENERIC_READ, 0);
    LARGE_INTEGER lockSize{};
    if (!GetFileSizeEx(lock.get(), &lockSize) || lockSize.QuadPart != 0)
        throw std::runtime_error("Invalid portable update lock");
    update::cleanWorkspace(workspace);

    const auto oldFiles = portableFiles(oldBuildInfo);
    const auto newFiles = portableFiles(newBuildInfo);
    if (!oldFiles.contains(update::assistantName) || !newFiles.contains(update::assistantName))
        throw std::runtime_error("This portable package does not ship an update assistant");
    const auto plan = update::changes(oldFiles, newFiles);
    try {
        update::writeNew(workspace / update::oldInventoryName, update::serializeInventory(oldFiles));
        update::writeNew(workspace / update::newInventoryName, update::serializeInventory(newFiles));
        update::writeNew(workspace / update::configurationName, portableDirectory.toUtf8().toStdString());
        update::writeNew(workspace / update::targetVersionName, targetVersion.toLatin1().toStdString());
        unpack(nativePath(zip).make_preferred(), zipSha256, zipSize, targetVersion, newFiles, workspace, plan, cancelled);
        update::validatePlan(root, workspace, plan);

        const auto assistant = root / update::assistantName;
        const auto verified = update::describe(update::openFile(assistant).get());
        if (verified != oldFiles.at(update::assistantName))
            throw std::runtime_error("The installed portable update assistant differs from the original package");
        const auto bytes = update::read(assistant, update::fileLimit);
        if (QCryptographicHash::hash(QByteArrayView(bytes.data(), static_cast<qsizetype>(bytes.size())),
                QCryptographicHash::Sha256).toHex().toStdString() != verified.sha256)
            throw std::runtime_error("The portable update assistant changed during preparation");
        update::writeNew(workspace / update::recoveryName, bytes);
        checkCancelled(cancelled);
    } catch (...) {
        update::cleanWorkspace(workspace);
        throw;
    }
    return std::make_shared<PreparedPortable>(PreparedPortable{workspace, std::move(lock)});
}

update::Handle handOffPortableUpdate(const PreparedPortable& plan)
{
    SECURITY_ATTRIBUTES security{sizeof(security), nullptr, TRUE};
    const update::Handle process(OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, TRUE, GetCurrentProcessId()));
    update::Handle drained(CreateEventW(&security, TRUE, FALSE, nullptr));
    HANDLE copy{};
    if (!process || !drained ||
        !DuplicateHandle(GetCurrentProcess(), plan.lock.get(), GetCurrentProcess(), &copy, 0, TRUE, DUPLICATE_SAME_ACCESS))
        throw std::runtime_error("Prepare inherited portable update handoff");
    const update::Handle lock(copy);
    const std::array handles{process.get(), drained.get(), lock.get()};
    update::launch(plan.workspace / update::recoveryName,
        L" --apply" + handleArgument(process.get()) + handleArgument(drained.get()) + handleArgument(lock.get()), handles);
    return drained;
}

void PortableStartup::begin(const QString& version, const QString& portableDirectory, const QString& readyArgument)
{
    update::fs::path exe;
    try { exe = update::modulePath(); }
    catch (...) { if (readyArgument.isEmpty()) return; throw; }

    const auto root = exe.parent_path();
    const auto installation = readInstallation(Files::qtPath(root), version, u"windows", u"x64");
    if (installation.packageKind != Core::UpdatePackageKind::WindowsPortableZip) {
        if (!readyArgument.isEmpty()) throw std::runtime_error("Portable startup receipt has the wrong installation kind");
        return;
    }
    workspace_ = root / update::workspaceName;
    update::Directory rootPins;
    try { rootPins = update::pinDirectory(root); }
    catch (...) { if (readyArgument.isEmpty()) return; throw; }

    const auto recoveryPending = [&] {
        if (!update::pathExists(workspace_)) return false;
        update::Directory workspacePins;
        try {
            workspacePins = update::pinDirectory(workspace_);
            update::checkWorkspace(workspace_);
        } catch (...) {
            // A foreign or unsupported workspace cannot own a transaction.
            if (readyArgument.isEmpty()) return false;
            throw;
        }
        return update::pathExists(workspace_ / update::pendingName) &&
            !update::pathExists(workspace_ / update::committedName) && !update::pathExists(workspace_ / update::revertedName);
    };
    try { executable_ = update::openFile(exe); }
    catch (...) { if (readyArgument.isEmpty() && !recoveryPending()) return; throw; }
    if (!recoveryPending()) {
        if (!readyArgument.isEmpty()) throw std::runtime_error("Portable startup receipt has no pending update");
        return;
    }
    const auto workspacePins = update::pinDirectory(workspace_);
    update::checkWorkspace(workspace_);
    bool ok{};
    const auto handle = readyArgument.toULongLong(&ok);
    if (!ok || !handle || update::read(workspace_ / update::targetVersionName, 64) != version.toLatin1().toStdString() ||
        update::read(workspace_ / update::configurationName, 4096) != portableDirectory.toUtf8().toStdString())
        throw std::runtime_error("Complete the pending portable update by running .huhucapture-update\\recover.exe");
    receipt_ = update::Handle(reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(handle)));
    if (WaitForSingleObject(receipt_.get(), 0) != WAIT_TIMEOUT)
        throw std::runtime_error("Invalid portable startup event");
}

void PortableStartup::ready()
{
    if (!receipt_) return;
    const auto pins = update::pinDirectory(workspace_);
    update::checkWorkspace(workspace_);
    update::writeNew(workspace_ / update::committedName, "");
    SetEvent(receipt_.get());
    receipt_ = update::Handle();
}

} // namespace HuhuCapture::Updates
