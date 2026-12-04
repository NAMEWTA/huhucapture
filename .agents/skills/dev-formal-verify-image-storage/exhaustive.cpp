#include "core/HistoryStack.h"
#include "core/MosaicPixels.h"
#include "core/RecordingResult.h"
#include "core/ScrollStitch.h"

#include <iostream>
#include <limits>
#include <string_view>

namespace {
using namespace HuhuCapture::Core;
using Bytes = std::vector<std::uint8_t>;

bool mosaic()
{
    unsigned cases = 0;
    for (int w : {1, 2}) for (int h : {1, 2}) for (int padding : {0, 1}) {
        const int stride = 4 * w + padding;
        for (unsigned mask = 0; mask < (1u << (4 * w * h)); ++mask) {
            Bytes input(2 + stride * h, 0x63);
            for (int y = 0; y < h; ++y) for (int x = 0; x < 4 * w; ++x)
                input[1 + y * stride + x] = mask & (1u << (4 * w * y + x)) ? 255 : 0;
            for (int block : {1, 2, 3}) {
                auto actual = input, expected = input;
                // Independent per-pixel definition of the block's source set.
                for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) for (int c = 0; c < 4; ++c) {
                    unsigned sum = 0, count = 0;
                    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i)
                        if (j / block == y / block && i / block == x / block) {
                            sum += input[1 + j * stride + 4 * i + c];
                            ++count;
                        }
                    expected[1 + y * stride + 4 * x + c] = static_cast<std::uint8_t>(sum / count);
                }
                if (!mosaicPixels(std::span(actual).subspan(1, h * stride), stride, w, h, block) || actual != expected) {
                    std::cerr << "mosaic mismatch w/h/padding/block/mask " << w << ' ' << h << ' ' << padding << ' ' << block << ' ' << mask << '\n';
                    return false;
                }
                ++cases;
            }
        }
    }
    std::cout << "mosaic complete " << cases << '\n';
    return true;
}

Bytes binary(unsigned bits, int count, int high)
{
    Bytes bytes(count);
    for (int i = 0; i < count; ++i) bytes[i] = (bits >> i) & 1u ? high : 0;
    return bytes;
}

double rowError(const Bytes& a, int start, const Bytes& b, int rows, int w)
{
    int sum = 0;
    for (int i = 0; i < rows * w; ++i) {
        const int diff = a[start * w + i] - b[i];
        sum += diff * diff;
    }
    return static_cast<double>(sum) / rows;
}

bool matching()
{
    unsigned cases = 0;
    for (int high : {200, 255}) for (int w : {1, 2}) for (int h = 1; h <= 4; ++h) {
        for (int s = 1; s <= h; ++s) for (unsigned a = 0; a < (1u << (w * h)); ++a) {
            const auto previous = binary(a, w * h, high);
            for (unsigned b = 0; b < (1u << (w * s)); ++b) {
                const auto current = binary(b, w * s, high);
                int top = 0, bottom = 0;
                double best = rowError(previous, 0, current, s, w);
                const double atZero = best;
                for (int row = 1; row <= h - s; ++row) {
                    const auto e = rowError(previous, row, current, s, w);
                    if (e < best) { best = e; top = row; }
                }
                best = atZero;
                for (int row = 1; row < s; ++row) {
                    const auto e = rowError(previous, row, current, s - row, w);
                    if (e < best) { best = e; bottom = row; }
                }
                if (best >= atZero * 0.9 || best > 40000.0) bottom = 0;
                if (findMostSimilarY(previous, h, current, s, w) != top ||
                    findScrollByBottomStrip(previous, current, w, s) != bottom) {
                    std::cerr << "match mismatch high/w/h/s/a/b " << high << ' ' << w << ' ' << h << ' ' << s << ' ' << a << ' ' << b << '\n';
                    return false;
                }
                ++cases;
            }
        }
    }
    std::cout << "matcher complete " << cases << '\n';
    return true;
}

bool historyBoundary()
{
    // The runner seeds a private copy of the real uint64_t counter at MAX-1.
    HistoryStack<int> history;
    auto* first = history.append(std::make_unique<int>(1));
    auto* last = history.append(std::make_unique<int>(2));
    auto unknown = history.ticket(nullptr);
    auto ticket = history.ticket(last);
    if (!first || !last || history.undo() != last) return false;
    bool released = false;
    auto* overflow = history.append(std::make_unique<int>(3), [&](int*) { released = true; });
    if (overflow || released || history.size() != 2 || history.activeCount() != 1 ||
        ticket.get() != last || unknown.get() || history.redo() != last) {
        std::cerr << "history exhaustion changed the redo branch or issued an invalid ID\n";
        return false;
    }
    std::cout << "history MAX-1, MAX, undo, exhausted append, resolve, redo passed\n";
    return true;
}

bool recording()
{
    const std::array stages{RecordingStage::Prepare, RecordingStage::Capture, RecordingStage::Encode, RecordingStage::Finalize};
    std::vector<std::optional<RecordingError>> errors{std::nullopt}, finalErrors{std::nullopt};
    for (auto stage : stages) for (int code : {0, -7}) {
        errors.push_back(RecordingError{stage, code});
        if (stage == RecordingStage::Finalize) finalErrors.push_back(errors.back());
    }
    unsigned cases = 0;
    for (auto frames : std::array<std::uint64_t, 3>{0, 1, UINT64_MAX})
    for (auto first : errors) for (auto finalError : finalErrors) for (bool finalized : {false, true}) {
        RecordingResult original;
        original.framesWritten = frames;
        original.firstError = first;
        original.finalizationError = finalError;
        original.finalized = finalized;
        for (auto event : errors) {
            auto actual = original;
            auto expectedFirst = first, expectedFinal = finalError;
            bool expectedFinished = finalized;
            if (event) {
                if (event->stage == RecordingStage::Finalize) {
                    actual.finish(false, event->code);
                    expectedFinished = false;
                    if (!expectedFinal) expectedFinal = event;
                } else {
                    actual.fail(event->stage, event->code);
                }
                if (!expectedFirst) expectedFirst = event;
            } else {
                actual.finish(true);
                expectedFinished = !finalError;
            }
            const bool ready = frames > 0 && expectedFinished && !expectedFirst;
            for (bool stop : {false, true}) {
                auto expected = frames ? RecordingCompletion::RecoverableFailure : RecordingCompletion::Failed;
                if (ready) expected = RecordingCompletion::Completed;
                else if (stop && !expectedFirst && !frames) expected = RecordingCompletion::Cancelled;
                if (actual.firstError != expectedFirst || actual.finalizationError != expectedFinal ||
                    actual.finalized != expectedFinished || actual.canArchive() != ready || actual.completion(stop) != expected) {
                    std::cerr << "recording result mismatch frames/finished/stop " << frames << ' ' << finalized << ' ' << stop << '\n';
                    return false;
                }
                ++cases;
            }
        }
    }
    std::cout << "recording outcomes complete " << cases << '\n';
    return true;
}
}

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    const std::string_view mode = argv[1];
    if (mode == "mosaic") return mosaic() ? 0 : 1;
    if (mode == "matching") return matching() ? 0 : 1;
    if (mode == "history") return historyBoundary() ? 0 : 1;
    if (mode == "recording") return recording() ? 0 : 1;
    return 2;
}
