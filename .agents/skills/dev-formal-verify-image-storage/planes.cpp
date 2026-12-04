#include "core/MediaFrame.h"
#include <array>
#include <cstdint>
#include <iostream>
#include <limits>

using HuhuCapture::Core::FramePlaneLayout;
using HuhuCapture::Core::validFramePlane;

namespace {
// Independent small-domain oracle: mark the actual byte addressed by each row
// and reject overlaps. Signed positions here are bounded by the explicit loops.
bool expected(const FramePlaneLayout& plane, std::size_t allocation)
{
    if (!plane.rows || !plane.rowBytes || !plane.size || plane.offset + plane.size > allocation)
        return false;
    std::array<bool, 8> used{};
    for (unsigned row = 0; row < plane.rows; ++row) {
        for (unsigned byte = 0; byte < plane.rowBytes; ++byte) {
            const int index = static_cast<int>(plane.firstRow) + static_cast<int>(row) * static_cast<int>(plane.stride)
                + static_cast<int>(byte);
            if (index < 0 || index >= static_cast<int>(plane.size) || used[index]) return false;
            used[index] = true;
        }
    }
    return true;
}
}

int main()
{
    unsigned cases = 0;
    FramePlaneLayout plane;
    for (plane.rows = 0; plane.rows <= 4; ++plane.rows)
    for (plane.rowBytes = 0; plane.rowBytes <= 4; ++plane.rowBytes)
    for (plane.stride = -5; plane.stride <= 5; ++plane.stride)
    for (plane.offset = 0; plane.offset <= 3; ++plane.offset)
    for (plane.firstRow = 0; plane.firstRow <= 8; ++plane.firstRow)
    for (plane.size = 0; plane.size <= 8; ++plane.size)
    for (int allocation = 0; allocation <= 10; ++allocation) {
        if (validFramePlane(plane, allocation) != expected(plane, allocation)) {
            std::cerr << "frame plane mismatch rows=" << plane.rows << " bytes=" << plane.rowBytes
                << " stride=" << plane.stride << " offset=" << plane.offset << " first=" << plane.firstRow
                << " size=" << plane.size << " allocation=" << allocation << '\n';
            return 1;
        }
        ++cases;
    }
    plane = {};
    plane.size = plane.rowBytes = plane.rows = 1;
    plane.stride = (std::numeric_limits<std::ptrdiff_t>::min)();
    if (!validFramePlane(plane, 1)) return 1;
    plane.rows = 2;
    if (validFramePlane(plane, 1)) return 1;
    std::cout << "frame plane layouts complete " << cases << "; PTRDIFF_MIN single/multiple rows passed\n";
}
