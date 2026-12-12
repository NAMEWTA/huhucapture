#include "probe.h"
#include "services/media/GifInspection.h"

#include <QClipboard>
#include <QCryptographicHash>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLineEdit>
#include <QPointer>
#include <QJsonDocument>
#include <QMimeData>
#include <QScreen>
#include <QUuid>
#include <QUrl>
#include <algorithm>
#include <iostream>

#ifdef Q_OS_WIN
#include "../windows_clipboard_read.h"
#else
#include <sys/resource.h>
#endif

namespace HuhuCapture::Tests::Performance {

Workspace::Workspace()
    : archive(std::make_shared<Media::MediaArchiveService>(files.filePath(QStringLiteral("archive")),
        [](const QString& path, Media::Kind kind, std::stop_token stop) {
            return kind == Media::Kind::Gif ? Media::inspectGif(path, {}, stop) : Media::inspectVideo(path, {}, stop);
        })),
      media(archive, clipboard, revealer, Media::videoThumbnail)
{
    require(files.isValid(), "Cannot create private workspace");
}

Media::Entry Workspace::onlyEntry() const
{
    const auto entries = archive->list();
    require(!entries.failure && entries.entries.size() == 1, "Expected exactly one completed archive");
    return entries.entries.front();
}

void Workspace::stop()
{
    drain(media);
    drain(clipboard);
    drain(revealer);
}

void Sample::add(const QString& name, qint64 start, qint64 end)
{
    require(end > start && (intervals.isEmpty() ||
        intervals.last().toObject().value("end").toInteger() <= start), "Invalid or overlapping wait");
    intervals.append(QJsonObject{{"name", name}, {"start", start}, {"end", end}});
    wait += end - start;
}

QString digest(QByteArrayView bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

QString pixelDigest(const QImage& image)
{
    require(!image.isNull(), "No image to compare");
    const auto pixels = image.convertToFormat(QImage::Format_ARGB32);
    require(!pixels.isNull(), "Cannot normalize pixels for comparison");
    QCryptographicHash hash(QCryptographicHash::Sha256);
    for (int y = 0; y < pixels.height(); ++y)
        hash.addData(QByteArrayView(reinterpret_cast<const char*>(pixels.constScanLine(y)), qsizetype(pixels.width()) * 4));
    return QString::fromLatin1(hash.result().toHex());
}

void verifyReceivedPixels(const QJsonObject& receipt, QSize size, const QString& pixels)
{
    require(receipt["width"] == size.width() && receipt["height"] == size.height() &&
        receipt["pixels"] == pixels, "Received pixels or image dimensions differ");
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    require(file.open(QIODevice::ReadOnly), "Cannot read completed file");
    const auto data = file.readAll();
    require(!data.isEmpty() && file.error() == QFile::NoError && data.size() == file.size(), "Incomplete file");
    return data;
}

void saveAs(QWidget* window, const QString& path, int timeout)
{
    QPointer<QWidget> parent(window);
    const auto chooser = [&] { return parent ? parent->findChild<QFileDialog*>("mediaSaveAsDialog") : nullptr; };
    waitFor([&] { return chooser() && chooser()->isVisible(); }, "No export dialog", timeout);
    auto* dialog = chooser();
    const QFileInfo file(path);
    dialog->setDirectory(file.absolutePath());
    // selectFile() cannot replace the active filename after asynchronous composition.
    auto* name = dialog->findChild<QLineEdit*>("fileNameEdit");
    require(name, "No filename field");
    name->setText(file.fileName());
    require(dialog->selectedFiles() == QStringList{path}, "Incorrect export destination");
    static_cast<QDialog*>(dialog)->accept();
}

Receiver::Receiver(const QString& kind)
{
    const auto marker = QUuid::createUuid().toString();
    QApplication::clipboard()->setText(marker);
    process_.setProcessChannelMode(QProcess::ForwardedErrorChannel);
    process_.start(QCoreApplication::applicationFilePath(), {"--isolated", "--receive", kind, marker});
    waitFor([&] { return process_.canReadLine() || process_.state() == QProcess::NotRunning; },
        "Clipboard reader did not start");
    require(process_.readLine().trimmed() == "ready", "Clipboard reader did not see the new marker");
}

Receiver::~Receiver()
{
    if (process_.state() != QProcess::NotRunning) {
        process_.kill();
        process_.waitForFinished();
    }
}

QJsonObject Receiver::result(qint64 notBefore)
{
    // On X11 the publisher's event loop must serve TARGETS and INCR transfers.
    waitFor([&] { return process_.state() == QProcess::NotRunning; }, "Clipboard transfer timed out");
    const auto result = QJsonDocument::fromJson(process_.readAllStandardOutput()).object();
    const auto read = result.value("read").toInteger();
    require(process_.exitStatus() == QProcess::NormalExit && process_.exitCode() == 0 &&
        read >= notBefore && read <= now(), "Clipboard reader rejected a missing or stale result");
    return result;
}

QImage verifyImageOutput(Sample& sample, const QByteArray& bytes, const QImage& expected,
    const QString& exported, const QJsonObject& receipt)
{
    const auto image = QImage::fromData(bytes, "PNG");
    require(!image.isNull() && image == expected, "Wrong archived pixels");
    const auto pixels = pixelDigest(image);
    if (receipt.isEmpty()) require(readFile(exported) == bytes, "Saved file differs from the archive");
    else {
        verifyReceivedPixels(receipt, image.size(), pixels);
        const auto hash = digest(bytes);
        require(receipt["bytes"] == bytes.size() && receipt["sha256"] == hash, "Wrong clipboard image bytes");
        sample.metrics["sha256"] = hash;
        sample.metrics["receiver"] = receipt;
    }
    sample.metrics["result"] = pixels;
    sample.metrics["bytes"] = bytes.size();
    sample.metrics["width"] = image.width();
    sample.metrics["height"] = image.height();
    return image;
}

namespace {
void print(const QJsonObject& result)
{
    std::cout << QJsonDocument(result).toJson(QJsonDocument::Compact).constData() << std::endl;
}

void receive(const QString& kind, const QString& marker)
{
    auto* clipboard = QApplication::clipboard();
    require(clipboard->text() == marker, "Stale clipboard before measurement");
    bool changed{};
    QObject listener;
    QObject::connect(clipboard, &QClipboard::dataChanged, &listener, [&] { changed = true; });
    std::cout << "ready" << std::endl;
    QEventLoop loop;
    QObject::connect(clipboard, &QClipboard::dataChanged, &loop, &QEventLoop::quit);
    QTimer::singleShot(180000, &loop, &QEventLoop::quit);
    if (!changed) loop.exec();
    require(changed, "No new clipboard publication");
    QJsonObject result;
    if (kind == "png") {
#ifdef Q_OS_WIN
        QByteArray bytes;
        {
            const ClipboardLock lock;
            const GlobalRead png(RegisterClipboardFormatW(L"PNG"));
            bytes = QByteArray(reinterpret_cast<const char*>(png.data), qsizetype(png.size));
        }
#else
        const auto bytes = clipboard->mimeData()->data(QStringLiteral("image/png"));
#endif
        result["read"] = now();
#ifdef Q_OS_WIN
        // GlobalSize can be larger than the PNG. Compare the exact encoded
        // stream through its IEND CRC, excluding any allocator padding.
        const auto endChunk = QByteArray::fromHex("0000000049454e44ae426082");
        const auto end = bytes.lastIndexOf(endChunk);
        require(end >= 0, "Incomplete clipboard PNG");
        bytes.truncate(end + endChunk.size());
#endif
        const auto image = QImage::fromData(bytes, "PNG");
        result["sha256"] = digest(bytes);
        result["pixels"] = pixelDigest(image);
        result["width"] = image.width();
        result["height"] = image.height();
        result["bytes"] = bytes.size();
    } else if (kind == "file") {
        const auto urls = clipboard->mimeData()->urls();
        result["read"] = now();
        require(urls.size() == 1 && urls.front().isLocalFile(), "Expected one local file");
        result["path"] = urls.front().toLocalFile();
    } else {
        const auto text = clipboard->text();
        result["read"] = now();
        require(kind == "text" && !text.isEmpty() && text != marker, "Expected newly published text");
        result["text"] = text;
    }
    print(result);
}

void loopback(Sample& sample)
{
    // Same event drain and display synchronization as the editor without
    // a document, then require a fresh external clipboard consumer twice.
    for (int i = 0; i < 100; ++i) {
        const auto begin = now();
        events();
        QGuiApplication::sync();
        sample.add("empty", begin, now());
    }
    for (int i = 0; i < 2; ++i) {
        Receiver reader("text");
        const auto begin = now();
        const auto value = QStringLiteral("identical clipboard contents");
        QApplication::clipboard()->setText(value);
        const auto receipt = reader.result(begin);
        require(receipt["text"] == value, "Clipboard loopback failed");
        sample.add("loopback", begin, receipt["read"].toInteger());
    }
    sample.metrics["result"] = "loopback";
}

void resourceUsage(QJsonObject& metrics)
{
#ifndef Q_OS_WIN
    for (const auto who : {RUSAGE_SELF, RUSAGE_CHILDREN}) {
        rusage usage{};
        require(getrusage(who, &usage) == 0, "Cannot read process counters");
        const auto prefix = who == RUSAGE_SELF ? QStringLiteral("process_") : QStringLiteral("child_");
        metrics[prefix + "rss_kib"] = qint64(usage.ru_maxrss);
        metrics[prefix + "cpu_us"] = qint64(usage.ru_utime.tv_sec + usage.ru_stime.tv_sec) * 1000000
            + usage.ru_utime.tv_usec + usage.ru_stime.tv_usec;
    }
#else
    Q_UNUSED(metrics);
#endif
}
} // namespace
} // namespace HuhuCapture::Tests::Performance

int main(int argc, char** argv)
{
    using namespace HuhuCapture::Tests::Performance;
    const auto entered = now();
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    QApplication app(argc, argv);
    app.setQuitOnLastWindowClosed(false);
    const auto args = app.arguments();
    const auto name = args.value(2);
    try {
        require(args.value(1) == "--isolated" && (app.platformName() == "xcb" || app.platformName() == "windows"),
            "Use --isolated only on a dedicated native test desktop");
        if (name == "--receive" && args.size() == 5) {
            receive(args[3], args[4]);
            return 0;
        }
        require(args.size() == 3, "Expected a single scenario name");
        Sample sample;
        qint64 previous = now(), longest{};
        QTimer heartbeat;
        heartbeat.setTimerType(Qt::PreciseTimer);
        QObject::connect(&heartbeat, &QTimer::timeout, &app, [&] {
            const auto at = now();
            longest = std::max(longest, at - previous);
            previous = at;
        });
        heartbeat.start(16);
        if (name == "loopback") loopback(sample);
        else if (name == "scroll-save" || name == "scroll-copy") scroll(sample, name == "scroll-copy");
        else if (name.startsWith("editor-") || name.startsWith("notes-")) edit(sample, name);
        else if (name == "startup" || name == "desktop" || name == "copy-1080" || name == "copy-4k" ||
            name.startsWith("record-"))
            desktop(sample, name, entered);
        else if (name.startsWith("history")) history(sample, name);
        else throw std::runtime_error("Unknown scenario");
        require(sample.wait > 0 && sample.metrics.contains("result"), "Missing timing or output");
        heartbeat.stop();
        sample.metrics["heartbeat_max_ns"] = std::max(longest, now() - previous);
        resourceUsage(sample.metrics);
        const auto* screen = app.primaryScreen();
        const QJsonArray desktop{screen->size().width(), screen->size().height(), screen->devicePixelRatio()};
        print({{"case", name}, {"ok", true}, {"desktop", desktop}, {"wait_ns", sample.wait}, {"intervals", sample.intervals},
            {"metrics", sample.metrics}, {"platform", app.platformName()}, {"qt", qVersion()}});
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        print({{"case", name}, {"ok", false}, {"error", error.what()}});
        return 1;
    }
}
