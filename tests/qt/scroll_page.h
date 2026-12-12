#pragma once

#include <QColorSpace>
#include <QPainter>
#include <QWheelEvent>
#include <QWidget>
#include <algorithm>

namespace HuhuCapture::Tests {

// Generated fixture is painted by a real native QWidget and scrolled only by
// the production Win32 SendInput/XTest adapter. It is not a fake frame provider.
// Physical row/column colors make every retained output pixel independently
// comparable to the displayed page without duplicating the stitch algorithm.
class Page final : public QWidget {
public:
    QImage pixels;
    int offset{}, wheels{}, paints{}, contentPaints{};
    bool nativeWheel{};
    int fixedRows{};
    qreal ratio{1};
    Page() { setWindowTitle(QStringLiteral("huhucapture real scrolling page")); resize(320, 240); }
    void initializePixels()
    {
        ratio = devicePixelRatioF();
        pixels = QImage(qRound(width() * ratio), qRound(1600 * ratio), QImage::Format_ARGB32);
        pixels.setColorSpace(QColorSpace::SRgb);
        for (int y = 0; y < pixels.height(); ++y) for (int x = 0; x < pixels.width(); ++x)
            pixels.setPixel(x, y, qRgb((y * 37 + x * 31) % 251, (y * 43 + x * 53) % 251, (y * 71 + x * 19) % 251));
        pixels.setDevicePixelRatio(ratio); repaint();
    }
protected:
    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this); painter.drawImage(QPointF(0, -offset), pixels);
        if (fixedRows) {
            painter.setClipRect(0, 0, width(), fixedRows);
            painter.drawImage(QPointF(), pixels);
        }
        ++paints; if (!pixels.isNull()) ++contentPaints;
    }
    void wheelEvent(QWheelEvent* event) override
    {
        if (event->angleDelta().y() < 0) offset += 24;
        else if (event->angleDelta().y() > 0) offset = std::max(0, offset - 24);
        nativeWheel = nativeWheel || event->spontaneous(); ++wheels; update(); event->accept();
    }
};

} // namespace HuhuCapture::Tests
