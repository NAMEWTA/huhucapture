#include "capture/ScrollCaptureModel.h"
#include "core/MosaicPixels.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <psapi.h>
#endif

namespace {
using Bytes = std::vector<std::uint8_t>;
using Clock = std::chrono::steady_clock;
using namespace HuhuCapture;

void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

std::size_t peakWorkingSet()
{
#ifdef _WIN32
    PROCESS_MEMORY_COUNTERS counters{};
    require(GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof counters), "process counters");
    return counters.PeakWorkingSetSize;
#else
    return 0;
#endif
}

void report(double ms, std::size_t initial, std::size_t peak, std::size_t processPeak, const Bytes& output)
{
    std::uint64_t hash = 14695981039346656037ull;
    for (const auto b : output) hash = (hash ^ b) * 1099511628211ull;
    std::cout << ms << ' ' << initial << ' ' << peak << ' ' << processPeak << ' ' << output.size() << ' ' << hash << '\n';
}

void mosaic()
{
    constexpr int w = 1537, h = 863, block = 12, stride = w * 4 + 13;
    Bytes original(h * stride), image, expected;
    unsigned state = 1;
    for (auto& b : original) { state = state * 1664525u + 1013904223u; b = state >> 24; }
    expected = original;
    for (int y = 0; y < h; y += block) for (int x = 0; x < w; x += block) {
        const int right = std::min(w, x + block), bottom = std::min(h, y + block);
        for (int c = 0; c < 4; ++c) {
            unsigned sum = 0;
            for (int j = y; j < bottom; ++j) for (int i = x; i < right; ++i) sum += original[j * stride + 4 * i + c];
            const auto mean = static_cast<std::uint8_t>(sum / ((right - x) * (bottom - y)));
            for (int j = y; j < bottom; ++j) for (int i = x; i < right; ++i) expected[j * stride + 4 * i + c] = mean;
        }
    }
    double ms = 0;
    for (int i = 0; i <= 6; ++i) {
        image = original;
        const auto start = Clock::now();
        require(Core::mosaicPixels(image, stride, w, h, block), "mosaic rejected");
        if (i) ms += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        require(image == expected, "mosaic channel or padding mismatch");
    }
    report(ms / 6, 0, 0, peakWorkingSet(), image);
}

void scroll(bool fuzzy)
{
    constexpr int w = 1280, h = 720, header = 16, step = 24, moves = 6, stride = w * 4;
    Bytes page((h + moves * step) * stride);
    unsigned state = 3;
    for (auto& b : page) { state = state * 1664525u + 1013904223u; b = state >> 24; }
    std::vector<Bytes> frames(moves + 1, Bytes(h * stride));
    auto expected = page;
    for (int i = 0; i <= moves; ++i) {
        std::copy_n(page.begin(), header * stride, frames[i].begin());
        std::copy_n(page.begin() + (header + i * step) * stride, (h - header) * stride, frames[i].begin() + header * stride);
        if (fuzzy) {
            // A different red value on each row prevents an exact strip match.
            for (int row = header; row < h; ++row)
                frames[i][row * stride + 2] = static_cast<std::uint8_t>(i * 30);
            std::copy(frames[i].begin() + header * stride, frames[i].end(), expected.begin() + (header + i * step) * stride);
        }
    }
    Capture::ScrollCaptureModel model;
    const auto start = Clock::now();
    require(model.begin(frames[0], w, h) == Capture::ScrollStartError::None, "scroll begin");
    const auto initial = model.allocatedBytes();
    auto peak = initial;
    for (int i = 1; i <= moves; ++i) {
        const auto moved = model.accept(frames[i], false);
        require(moved.appended && moved.next == Capture::ScrollNextStep::Scroll && model.height() == h + i * step, "scroll append");
        const auto idle = model.accept(frames[i], false);
        require(!idle.appended && idle.next == Capture::ScrollNextStep::Scroll, "stationary sample");
        peak = std::max(peak, model.allocatedBytes());
    }
    auto result = model.takePixels();
    const auto ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    const auto processPeak = peakWorkingSet();
    require(result == expected, "scroll reconstructed different bytes");
    report(ms, initial, peak, processPeak, result);
}
}

int main(int argc, char** argv)
{
    try {
        if (argc != 2) return 2;
        if (std::string_view(argv[1]) == "mosaic") mosaic();
        else if (std::string_view(argv[1]) == "scroll") scroll(false);
        else if (std::string_view(argv[1]) == "scroll-fuzzy") scroll(true);
        else return 2;
    } catch (const std::exception& failure) {
        std::cerr << failure.what() << '\n';
        return 1;
    }
}
