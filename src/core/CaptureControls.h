#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace HuhuCapture::Core {

// UI-owned native surfaces, published as one immutable value. A platform
// worker validates these actual surfaces against its real readback; this is
// not a requested black-out rectangle or a claim that exclusion succeeded.
enum class CaptureControlPlacement { Excluded, Hidden, Outside };
struct CaptureControlSurface {
    std::uintptr_t nativeId{};
    CaptureControlPlacement placement{CaptureControlPlacement::Hidden};
};
struct CaptureControlSnapshot {
    std::vector<CaptureControlSurface> surfaces;
};
struct CaptureControls {
    // Null closes frame admission while a native surface is being replaced.
    // Workers retain their snapshot through readback and check it again before
    // publishing pixels. No GUI callback or mutex is held across native I/O.
#ifdef __cpp_lib_atomic_shared_ptr
    std::atomic<std::shared_ptr<const CaptureControlSnapshot>> snapshot;
#else
    // libc++ without the C++20 specialization. Only the pointer exchange
    // needs serialization, never the native readback or snapshot destruction.
    class SnapshotSlot {
        using Value = std::shared_ptr<const CaptureControlSnapshot>;
        mutable std::mutex mutex;
        Value current;
    public:
        Value load(std::memory_order = std::memory_order_seq_cst) const {
            std::lock_guard guard(mutex);
            return current;
        }
        void store(Value next, std::memory_order = std::memory_order_seq_cst) {
            std::lock_guard guard(mutex);
            current.swap(next);
        }
    } snapshot;
#endif
};

} // namespace HuhuCapture::Core
