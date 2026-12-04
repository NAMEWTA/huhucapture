#pragma once

#include "core/PixelBuffer.h"
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <span>
#include <vector>

namespace HuhuCapture::Core {

// All images use tightly packed, top-down BGRA pixels. This layer owns no
// windows, device contexts or timers, so matching can be verified independently.
inline bool imageByteCount(int width, int height, std::size_t channels, std::size_t& bytes)
{
    const auto layout = pixelLayout(width, height, channels);
    bytes = layout ? layout->bytes : 0;
    return layout.has_value();
}

inline bool toGrayscale(std::span<const std::uint8_t> bgra, int width, int height,
                        std::vector<std::uint8_t>& gray)
{
    std::size_t bytes{};
    if (!imageByteCount(width, height, 4, bytes) || bgra.size() < bytes) return false;
    gray.resize(bytes / 4);
    for (std::size_t i = 0; i < gray.size(); ++i) {
        const auto* pixel = bgra.data() + i * 4;
        gray[i] = static_cast<std::uint8_t>((pixel[0] * 114 + pixel[1] * 587 + pixel[2] * 299) / 1000);
    }
    return true;
}

namespace Detail {
inline double stripError(const std::uint8_t* previous, const std::uint8_t* current,
    int width, int rows, double bestError)
{
    // Integers through 2^53 have exact double representations. Grouping a
    // row is equivalent to adding each square in order within that range.
    constexpr auto exactPixels = (std::uint64_t{1} << 53) / (255 * 255);
    const bool exact = static_cast<unsigned>(width) <= (std::numeric_limits<std::uint32_t>::max)() / (255 * 255) &&
        static_cast<std::uint64_t>(width) * rows <= exactPixels;
    double error = 0;
    for (int row = 0; row < rows; ++row) {
        if (exact) {
            std::uint32_t rowSum = 0;
            for (int x = 0; x < width; ++x) {
                const int diff = previous[x] - current[x];
                rowSum += static_cast<unsigned>(diff * diff);
            }
            error += static_cast<double>(rowSum);
        } else {
            for (int x = 0; x < width; ++x) {
                const int diff = previous[x] - current[x];
                error += diff * diff;
            }
        }
        if (error / rows >= bestError) break;
        previous += width;
        current += width;
    }
    return error / rows;
}
} // namespace Detail

inline int findMostSimilarY(std::span<const std::uint8_t> previous, int previousHeight,
                            std::span<const std::uint8_t> current, int stripHeight, int width)
{
    std::size_t previousBytes{}, stripBytes{};
    if (!imageByteCount(width, previousHeight, 1, previousBytes) ||
        !imageByteCount(width, stripHeight, 1, stripBytes) ||
        previous.size() < previousBytes || current.size() < stripBytes || previousHeight < stripHeight) return 0;
    // A zero squared error wins outright. Search in the original row order
    // so repeated identical strips still choose the earliest offset.
    for (int y = 0; y <= previousHeight - stripHeight; ++y) {
        if (std::memcmp(previous.data() + static_cast<std::size_t>(y) * width, current.data(), stripBytes) == 0)
            return y;
    }
    double bestError = std::numeric_limits<double>::max();
    int bestY = 0;
    for (int y = 0; y <= previousHeight - stripHeight; ++y) {
        const double average = Detail::stripError(previous.data() + static_cast<std::size_t>(y) * width,
            current.data(), width, stripHeight, bestError);
        if (average < bestError) {
            bestError = average;
            bestY = y;
        }
    }
    return bestY;
}

inline int findScrollByBottomStrip(std::span<const std::uint8_t> previous,
                                   std::span<const std::uint8_t> current, int width, int stripHeight)
{
    std::size_t bytes{};
    if (!imageByteCount(width, stripHeight, 1, bytes) || previous.size() < bytes || current.size() < bytes) return 0;
    double bestError = std::numeric_limits<double>::max();
    double errorAtZero = bestError;
    int bestOffset = 0;
    for (int offset = 0; offset < stripHeight; ++offset) {
        const int rows = stripHeight - offset;
        const double average = Detail::stripError(previous.data() + static_cast<std::size_t>(offset) * width,
            current.data(), width, rows, bestError);
        if (offset == 0) {
            errorAtZero = average;
            if (errorAtZero == 0.0) return 0;
        }
        if (average < bestError) {
            bestError = average;
            bestOffset = offset;
            if (bestError == 0.0) break;
        }
    }
    // Keep the existing matching thresholds and row-normalized scoring exactly.
    if (bestOffset <= 0 || bestError >= errorAtZero * 0.9 || bestError > 40000.0) return 0;
    return bestOffset;
}

inline bool appendScrollFrame(std::vector<std::uint8_t>& output, int width, int& resultHeight,
                              std::span<const std::uint8_t> frame, int frameHeight,
                              int changeStartY, int scrollOffset)
{
    std::size_t originalBytes{}, frameBytes{}, resultBytes{};
    if (!imageByteCount(width, resultHeight, 4, originalBytes) || output.size() != originalBytes ||
        !imageByteCount(width, frameHeight, 4, frameBytes) || frame.size() != frameBytes ||
        frameHeight > resultHeight || changeStartY < 0 || changeStartY >= frameHeight ||
        scrollOffset <= 0 || scrollOffset > frameHeight - changeStartY ||
        resultHeight > std::numeric_limits<int>::max() - scrollOffset) return false;
    const int newHeight = resultHeight + scrollOffset;
    if (!imageByteCount(width, newHeight, 4, resultBytes)) return false;
    const auto stride = static_cast<std::size_t>(width) * 4;
    const auto destination = static_cast<std::size_t>(resultHeight - frameHeight + scrollOffset + changeStartY) * stride;
    const auto source = static_cast<std::size_t>(changeStartY) * stride;
    // Geometric vector capacity growth amortizes allocations. Only the incoming
    // frame's overlapping tail is written; the accumulated image is not recopied.
    output.resize(resultBytes);
    std::copy(frame.begin() + source, frame.end(), output.begin() + destination);
    resultHeight = newHeight;
    return true;
}

} // namespace HuhuCapture::Core
