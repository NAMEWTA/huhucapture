#pragma once

#include "core/PixelBuffer.h"
#include <QRect>
#include <cstring>

namespace HuhuCapture::Platform::MacOS {

// One pass from a padded, read-locked BGRA surface into the final packed
// desktop or selection. Validate the entire addressed range before writing.
inline bool copyOpaqueTile(std::span<const std::uint8_t> source, std::size_t pitch,
    const QRect& destination, std::span<std::uint8_t> output, std::size_t stride) noexcept
{
    const auto layout = Core::pixelLayout(destination.width(), destination.height(), 4);
    if (!layout || destination.left() < 0 || destination.top() < 0 ||
        pitch < layout->stride || stride < layout->stride) return false;
    const auto x = std::size_t(destination.left()) * 4;
    const auto y = std::size_t(destination.top());
    const auto height = std::size_t(destination.height());
    if (x > stride - layout->stride || height > source.size() / pitch ||
        y + height > output.size() / stride) return false;
    for (std::size_t line = 0; line < height; ++line) {
        const auto* in = source.data() + line * pitch;
        auto* out = output.data() + (line + y) * stride + x;
        for (std::size_t column = 0; column < layout->stride; column += 4) {
            std::uint32_t pixel;
            std::memcpy(&pixel, in + column, sizeof(pixel));
            pixel |= 0xff000000u; // Apple Silicon is little-endian.
            std::memcpy(out + column, &pixel, sizeof(pixel));
        }
    }
    return true;
}

} // namespace HuhuCapture::Platform::MacOS
