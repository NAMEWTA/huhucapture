#pragma once

#include "app/MediaWorkspace.h"
#include "services/desktop/FileRevealer.h"
#include "services/desktop/SystemClipboard.h"

#include <QApplication>
#include <QElapsedTimer>
#include <QImage>
#include <QJsonArray>
#include <QJsonObject>
#include <QProcess>
#include <QTemporaryDir>
#include <QThread>
#include <QTimer>
#include <chrono>
#include <stdexcept>

namespace HuhuCapture::Application { class DesktopApplication; }

namespace HuhuCapture::Tests::Performance {

inline void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

inline qint64 now()
{
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}

inline void events()
{
    QCoreApplication::sendPostedEvents();
    QApplication::processEvents(QEventLoop::AllEvents, 2);
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

template<class Predicate>
void waitFor(Predicate ready, const char* message, int timeout = 20000)
{
    QElapsedTimer timer;
    timer.start();
    while (!ready()) {
        require(timer.elapsed() < timeout, message);
        events();
        if (!ready()) QThread::msleep(1);
    }
}

template<class Service>
void drain(Service& service)
{
    bool finished{};
    QObject listener;
    QObject::connect(&service, &Service::shutdownFinished, &listener, [&] { finished = true; });
    service.shutdown();
    waitFor([&] { return finished; }, "Service did not drain");
}

struct Workspace {
    QTemporaryDir files;
    std::shared_ptr<Media::MediaArchiveService> archive;
    Desktop::SystemClipboard clipboard;
    Desktop::FileRevealer revealer;
    Application::MediaWorkspace media;

    Workspace();
    Media::Entry onlyEntry() const;
    void stop();
};

QString digest(QByteArrayView bytes);
QString pixelDigest(const QImage& image);
void verifyReceivedPixels(const QJsonObject& receipt, QSize size, const QString& pixels);
QByteArray readFile(const QString& path);
void saveAs(QWidget* window, const QString& path, int timeout = 20000);

// The reader starts before the operation, on the same host monotonic clock.
// Its receipt time excludes hashing, decoding, and process teardown.
class Receiver final {
public:
    explicit Receiver(const QString& kind = QStringLiteral("png"));
    ~Receiver();
    QJsonObject result(qint64 notBefore);
private:
    QProcess process_;
};

struct Sample {
    QJsonObject metrics;
    QJsonArray intervals;
    qint64 wait{};
    void add(const QString& name, qint64 start, qint64 end);
};

QImage verifyImageOutput(Sample& sample, const QByteArray& bytes, const QImage& expected,
    const QString& exported, const QJsonObject& receipt);
void scroll(Sample& sample, bool copy);
void edit(Sample& sample, const QString& scenario);
void desktop(Sample& sample, const QString& scenario, qint64 entered);
void history(Sample& sample, const QString& scenario);
void record(Sample& sample, const QString& scenario, Application::DesktopApplication& app,
    QWidget& fixture, const QString& directory);

} // namespace HuhuCapture::Tests::Performance
