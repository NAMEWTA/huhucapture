#ifndef HUHUCAPTURE_NATIVE_H
#define HUHUCAPTURE_NATIVE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Private GIF ABI. Keep handles alive until concurrent calls finish. */
typedef struct HuhuCancellation HuhuCancellation;

enum HuhuStatus {
    HUHU_OK = 0,
    HUHU_INVALID_ARGUMENT = -1,
    HUHU_IO = -3,
    HUHU_CANCELLED = -4,
    HUHU_LENGTH_MISMATCH = -8,
    HUHU_INVALID_MEDIA = -9,
    HUHU_PANIC = -12,
    HUHU_LIMIT_EXCEEDED = -13
};

uint32_t huhu_native_abi_version(void);

/* Independent, monotonic cancellation for synchronous media inspection.
 * Request is nonblocking and may run concurrently with validation or other
 * requests; it invokes no callback. The caller must keep the handle live and
 * join all validators/requesters before free. There is no reset/reuse after a
 * request. For C++ stop_token, keep a stop_callback that calls request alive
 * during validation; destroy that callback before freeing this handle.
 */
int32_t huhu_cancellation_create(HuhuCancellation** result);
int32_t huhu_cancellation_request(const HuhuCancellation* cancellation);
void huhu_cancellation_free(HuhuCancellation* cancellation);

typedef struct HuhuGifLimits {
    uint64_t max_input_bytes;
    uint64_t max_canvas_pixels;
    uint64_t max_total_pixels;
    uint32_t max_frames;
    uint32_t max_metadata_bytes;
} HuhuGifLimits;

typedef struct HuhuGifInfo {
    uint32_t width;
    uint32_t height;
    uint32_t frames;
    uint32_t reserved;
    uint64_t decoded_pixels;
    uint64_t duration_ms;
} HuhuGifInfo;

/* Strictly decodes every frame of one ordinary GIF file with the pinned gif
 * decoder. Requires complete pixel data, LZW end codes, a GIF trailer and
 * physical EOF; checks dimensions, frame bounds, palette indices and budgets.
 * All limits are nonzero; input <=32 GiB, canvas <=65535*65535 pixels,
 * metadata <=16 MiB. Cumulative pixels counts decoded frame rectangles.
 * Uses a fixed 64 KiB pixel buffer, never all frames at once. Does no Qt call.
 * Call on a worker after closing the staging writer. Keep the file
 * immutable during validation. A non-null cancellation handle can stop
 * reads and decoding. Info is zero on any failure.
 */
int32_t huhu_gif_validate_file(const uint8_t* path, size_t length,
    const HuhuGifLimits* limits,
    const HuhuCancellation* cancellation, HuhuGifInfo* result);

#ifdef __cplusplus
}
#endif
#endif
