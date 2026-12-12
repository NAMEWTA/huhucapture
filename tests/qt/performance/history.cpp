#include "probe.h"
#include "services/media/VideoInspection.h"
#include "ui/qt/DesktopTheme.h"
#include "ui/qt/HistoryWindow.h"

#include <QAbstractButton>
#include <QDir>
#include <QFile>
#include <QPainter>
#include <QPointer>
#include <algorithm>
#include <future>

namespace HuhuCapture::Tests::Performance {
namespace {
namespace ui = UI::Qt;

Media::Kind kindAt(int index)
{
    if (index % 10 == 9) return Media::Kind::Mp4;
    return index % 10 == 8 ? Media::Kind::Gif : Media::Kind::Png;
}

QImage picture(int index)
{
    QImage image(160, 90, QImage::Format_RGB32);
    image.fill(qRgb(45 + index % 127, 37 + index / 100, 184));
    return image;
}

QStringList populate(const QString& directory, int count)
{
    require(QDir().mkpath(directory), "Unable to create isolated history");
    if (!count) return {};
    const auto mp4 = readFile(qEnvironmentVariable("HUHUCAPTURE_PERF_MP4"));
    require(digest(mp4) == "60b814a937bf596df81a7364226ee2f9a69723c778e3a34f45071ca823c3f567",
        "Expected valid.mp4 from the CI video fixtures");
    const auto gif = QByteArray::fromHex("47494638396101000100800000000000ffffff21f90401000000002c00000000010001000002024401003b");
    QStringList names;
    // Each ten entries contain eight PNG, one GIF and one MP4. The expected
    // order comes from numeric sequence, independent of the production parser.
    for (int i = 0; i < count; ++i) {
        const auto kind = kindAt(i);
        const auto extension = kind == Media::Kind::Mp4 ? "mp4" : kind == Media::Kind::Gif ? "gif" : "png";
        const auto name = QStringLiteral("20260101-123456-%1.%2").arg(count - i, 3, 10, QChar('0')).arg(extension);
        names.push_back(name);
        QFile file(QDir(directory).filePath(name));
        require(file.open(QIODevice::WriteOnly | QIODevice::NewOnly), "Cannot populate history");
        if (kind == Media::Kind::Png) require(picture(i).save(&file, "PNG"), "Cannot write PNG");
        else {
            const auto& data = kind == Media::Kind::Mp4 ? mp4 : gif;
            require(file.write(data) == data.size(), "Cannot write media");
        }
        require(file.flush(), "Cannot flush media");
    }
    return names;
}

QRect centerPatch(const QImage& cover)
{
    return {cover.rect().center() - QPoint(4, 4), QSize(8, 8)};
}

// A placeholder also produces a valid button grab. Check the unbadged
// center against the independently prepared fixture at the same scale.
void checkVideoPreviews(const QList<QImage>& covers)
{
    if (covers.isEmpty()) return;
    const auto path = qEnvironmentVariable("HUHUCAPTURE_PERF_MP4");
    const auto frame = std::async(std::launch::async, [path] { return Media::videoThumbnail(path, 320); }).get();
    require(!frame.failure && !frame.image.isNull(), "No reference video frame");
    for (const auto& cover : covers) {
        QImage expected(cover.size(), QImage::Format_RGB32);
        expected.fill(Qt::black);
        QPainter painter(&expected);
        painter.setRenderHint(QPainter::SmoothPixmapTransform);
        const auto size = frame.image.size().scaled(cover.size(), Qt::KeepAspectRatio);
        const QPoint corner((cover.width() - size.width()) / 2, (cover.height() - size.height()) / 2);
        painter.drawImage(QRect(corner, size), frame.image);
        require(painter.end(), "Cannot render the reference frame");
        const auto patch = centerPatch(cover);
        require(cover.copy(patch).convertToFormat(QImage::Format_RGB32) == expected.copy(patch),
            "Wrong video cover");
    }
}

int verifyPage(ui::HistoryWindow& view, const QStringList& expected, int offset, QList<QImage>& videos)
{
    const auto end = std::min(int(expected.size()), offset + 20);
    for (int i = offset; i < end; ++i) {
        auto* button = view.findChild<QAbstractButton*>(QStringLiteral("historyPreview%1").arg(i));
        require(button && button->accessibleName().endsWith(expected[i]), "Wrong item order");
        const auto preview = button->grab().toImage();
        require(!preview.isNull(), "No painted thumbnail");
        const auto kind = kindAt(i);
        if (kind == Media::Kind::Mp4) videos.append(preview);
        else {
            // The one-pixel GIF is transparent. Its center shows the canvas
            // color without the fallback label drawn when decoding fails.
            const auto color = kind == Media::Kind::Png ? picture(i).pixelColor(0, 0) :
                ui::DesktopTheme::color(ui::DesktopTheme::Metrics::canvas);
            const auto patch = centerPatch(preview);
            for (int y = patch.top(); y <= patch.bottom(); ++y)
                for (int x = patch.left(); x <= patch.right(); ++x)
                    require(preview.pixelColor(x, y) == color, "Wrong PNG or GIF cover");
        }
    }
    return end - offset;
}
} // namespace

void history(Sample& sample, const QString& scenario)
{
    const int count = scenario == "history-empty" ? 0 : scenario == "history-small" ? 10 :
        scenario == "history" ? 1000 : scenario == "history-10k" ? 10000 : -1;
    require(count >= 0, "Invalid history size");
    Workspace workspace;
    const auto expected = populate(workspace.archive->directory(), count);
    const auto started = now();
    QPointer<ui::HistoryWindow> window = workspace.media.openHistory();
    require(window, "No history");
    quint64 requested{};
    QObject listener;
    QObject::connect(window, &ui::HistoryWindow::thumbnailsRequested, &listener,
        [&](quint64 generation) { requested = generation; });
    waitFor([&] { return !window->loading(); }, "History listing did not complete");
    const auto listed = now();
    const auto visible = [&] {
        // Page changes defer the batch to the next event-loop turn. An idle
        // worker pool before this generation is dispatched is not completion.
        waitFor([&] { return (!count || (requested && requested == window->thumbnailGeneration())) &&
            !workspace.media.busy(); }, "Cover work did not complete");
        QGuiApplication::sync();
    };
    visible();
    sample.add("first-page", started, now());
    sample.metrics["listing_ns"] = listed - started;
    require(window->entryCount() == count, "Incomplete listing");
    QList<QImage> videos;
    int covers = verifyPage(*window, expected, 0, videos);
    if (count > 20) {
        for (const int first : {20, 0}) {
            const auto begin = now();
            window->selectEntry(first);
            visible();
            sample.add(first ? "next-page" : "return", begin, now());
            require(window->page() == first / 20, "Page missing");
            covers += verifyPage(*window, expected, first, videos);
        }
    }
    if (count) {
        for (const int index : {0, 9}) {
            Receiver reader(index ? "file" : "png");
            const auto before = now();
            window->selectEntry(index);
            require(window->requestCommand(ui::HistoryCommand::Copy), "History copy rejected");
            waitFor([&] { return !window->commandPending() && !workspace.media.busy(); }, "Copy did not settle");
            const auto completed = now();
            const auto receipt = reader.result(before);
            sample.metrics[index ? "file_receiver" : "png_receiver"] = receipt;
            sample.add(index ? "copy-video" : "copy-png", before, std::max(completed, receipt["read"].toInteger()));
            if (index) {
                const auto path = QDir(workspace.archive->directory()).filePath(expected[index]);
                require(receipt["path"] == path && QFile::exists(path), "Wrong video path");
                sample.metrics["archive"] = path;
            } else {
                const auto image = picture(index);
                const auto pixels = pixelDigest(image);
                verifyReceivedPixels(receipt, image.size(), pixels);
                sample.metrics["png_pixels"] = pixels;
            }
        }
    }
    window->close();
    waitFor([&] { return !window; }, "History window did not close");
    workspace.stop();
    checkVideoPreviews(videos);
    sample.metrics["covers"] = covers;
    // A separate repeat isolates the synchronous list operation. Exclude it
    // from the UI journey and compare the full order, including unvisited rows.
    const auto entries = std::async(std::launch::async, [archive = workspace.archive] {
        const auto before = now();
        auto listing = archive->list();
        return std::pair{now() - before, std::move(listing)};
    }).get();
    require(!entries.second.failure && entries.second.entries.size() == size_t(count), "Listing failed");
    for (int i = 0; i < count; ++i)
        require(entries.second.entries[i].name == expected[i], "Unexpected archive order");
    sample.metrics["repeat_list_ns"] = entries.first;
    sample.metrics["count"] = count;
    sample.metrics["result"] = digest(expected.join('\n').toUtf8());
}
} // namespace HuhuCapture::Tests::Performance
