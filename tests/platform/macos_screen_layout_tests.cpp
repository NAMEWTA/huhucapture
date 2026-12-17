#include "platform/macos/MacScreenLayout.h"
#include "platform/macos/MacCapturePixels.h"
#include <array>

#include <iostream>
#include <stdexcept>

namespace mac = HuhuCapture::Platform::MacOS;
using HuhuCapture::Core::FrameTransform;

namespace {
void require(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}

mac::Screen screen(quintptr id, QRect points, int scale, FrameTransform rotation = {})
{
    return {id, points, scale, rotation, {}};
}

void verifyMappings(const mac::Layout& screens)
{
    for (const auto& item : screens) {
        for (const auto pixel : {item.pixels.topLeft(), item.pixels.center(), item.pixels.bottomRight()}) {
            const auto point = mac::toPoints(screens, pixel);
            require(point && mac::toPixels(screens, *point) == pixel, "point/pixel round trip");
        }
    }
}
} // namespace

int main()
try {
    const auto primary = screen(5, {0, 0, 1470, 956}, 2);
    mac::Layout laptop{primary};
    require(mac::arrange(laptop), "Retina layout");
    require(laptop[0].pixels == QRect(0, 0, 2940, 1912), "Retina backing dimensions");
    require(mac::toPixels(laptop, {1469.5, 955.5}) == QPoint(2939, 1911), "last backing pixel");
    require(!mac::toPixels(laptop, {1470, 0}), "exclusive logical right edge");
    require(!mac::toPoints(laptop, {0, 1912}), "exclusive backing bottom edge");
    verifyMappings(laptop);

    const auto left = screen(2, {-1920, 0, 1920, 1080}, 1);
    const auto right = screen(7, {1470, 0, 1080, 1920}, 1, FrameTransform::Rotate90);
    const auto upper = screen(9, {0, -900, 1440, 900}, 2);
    mac::Layout mixed{right, upper, primary, left};
    require(mac::arrange(mixed), "mixed-scale layout");
    require(mixed[0].pixels == QRect(-1920, 0, 1920, 1080), "left display negative origin");
    require(mixed[1].pixels == laptop[0].pixels, "primary keeps origin");
    require(mixed[2].pixels == QRect(2940, 0, 1080, 1920) &&
        mixed[2].rotation == FrameTransform::Rotate90, "rotation is already baked into display pixels");
    require(mixed[3].pixels == QRect(0, -1800, 2880, 1800), "upper display negative origin");
    require(!mac::toPoints(mixed, {-1, -1}) && !mac::toPixels(mixed, {-1, -1}), "desktop gaps");
    require(mac::toPixels(mixed, {1470, 0}) == QPoint(2940, 0), "mixed scale boundary");
    verifyMappings(mixed);
    mac::Layout reordered{primary, left, upper, right};
    require(mac::arrange(reordered) && reordered == mixed, "stable enumeration independent of display order");

    for (mac::Layout invalid : {mac::Layout{}, mac::Layout{primary, primary},
             mac::Layout{primary, screen(5, {1470, 0, 100, 100}, 1)},
             mac::Layout{primary, screen(6, {1469, 0, 100, 100}, 1)},
             mac::Layout{screen(0, {0, 0, 1, 1}, 1)}, mac::Layout{screen(1, {}, 1)},
             mac::Layout{screen(1, {0, 0, 100, 100}, 0)}, mac::Layout{screen(1, {0, 0, 65536, 1}, 2)}})
        require(!mac::arrange(invalid), "ambiguous or invalid layout accepted");
    // Two padded BGRA rows. Only the intended tile can change and the
    // source alpha (including 0 and 128) must not survive screen capture.
    const std::array<std::uint8_t, 24> padded{
        1, 2, 3, 0, 4, 5, 6, 128, 100, 100, 100, 100,
        7, 8, 9, 88, 10, 11, 12, 255, 100, 100, 100, 100};
    const std::array<std::uint8_t, 36> expected{
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 1, 2, 3, 255, 4, 5, 6, 255,
        0, 0, 0, 0, 7, 8, 9, 255, 10, 11, 12, 255};
    std::array<std::uint8_t, 36> assembled{};
    require(mac::copyOpaqueTile(padded, 12, {1, 1, 2, 2}, assembled, 12) && assembled == expected,
        "padded rows become opaque top-down BGRA");
    require(!mac::copyOpaqueTile(padded, 7, {0, 0, 2, 2}, assembled, 12) &&
        !mac::copyOpaqueTile(padded, 13, {0, 0, 2, 2}, assembled, 12) &&
        !mac::copyOpaqueTile(padded, 12, {-1, 0, 2, 2}, assembled, 12) &&
        !mac::copyOpaqueTile(padded, 12, {2, 0, 2, 2}, assembled, 12) &&
        !mac::copyOpaqueTile(padded, 12, {0, 2, 2, 2}, assembled, 12) &&
        !mac::copyOpaqueTile(padded, 12, {0, 0, 2, 2}, assembled, 0) && assembled == expected,
        "invalid stride or extent rejected before publication");
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
