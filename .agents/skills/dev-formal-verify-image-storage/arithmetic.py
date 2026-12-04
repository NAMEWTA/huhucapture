"""Inductive obligations over the documented integer/byte-array model."""
from z3 import And, Array, BitVec, BitVecSort, BitVecVal, Bool, If, Implies, IntSort, Ints
from z3 import Not, Or, Select, Solver, UGT, ULT, get_version_string, sat, unsat


def prove(name, preconditions, conclusion):
    solver = Solver()
    solver.set(timeout=20000)
    solver.add(*preconditions)
    if solver.check() != sat:
        raise RuntimeError(f"{name}: assumptions unsatisfiable or undecided")
    solver.add(Not(conclusion))
    answer = solver.check()
    if answer != unsat:
        raise RuntimeError(f"{name}: {solver.model() if answer == sat else solver.reason_unknown()}")
    print("UNSAT", name)


def main():
    print("Z3", get_version_string())
    n, d, limit, q = Ints("n d limit q")
    # Euclidean division q = floor(limit/d), with positive d. Apply twice
    # for pixelLayout and once for the channel accumulator overflow check.
    prove("checked unsigned product", [n >= 0, d > 0, limit >= 0, q * d <= limit, limit < (q + 1) * d],
          (n <= q) == (n * d <= limit))
    w, h, stride, x, y, block, channel = Ints("w h stride x y block channel")
    bounds = [w > 0, h > 0, stride >= 4 * w, x >= 0, x < w, y >= 0, y < h, block > 0]
    right = x + If(block < w - x, block, w - x)
    bottom = y + If(block < h - y, block, h - y)
    prove("partial block progress", bounds, And(x < right, right <= w, y < bottom, bottom <= h))
    prove("channel within row and image", bounds + [channel >= 0, channel < 4],
          And(4 * x + channel < stride, y * stride + 4 * x + channel < h * stride))
    j = Ints("j")[0]
    prove("row replication uses disjoint active bytes", bounds + [y < j, j < bottom],
          And(y * stride + 4 * right <= j * stride + 4 * x, j * stride + 4 * right <= h * stride))
    seen, total, value, area = Ints("seen total value area")
    prove("channel sum induction", [0 <= seen, seen < area, 0 <= total, total <= 255 * seen,
                                    value >= 0, value <= 255, area * 255 <= 2**64 - 1],
          And(total + value <= 255 * (seen + 1), total + value <= 2**64 - 1))
    prove("integer average fits byte", [area > 0, total >= 0, total <= 255 * area],
          And(total / area >= 0, total / area <= 255))
    old, frame, header, step, i = Ints("old frame header step i")
    append = [old >= frame, frame > 0, header >= 0, header < frame,
              step > 0, step <= frame - header, stride > 0]
    dest = (old - frame + step + header) * stride
    end = (old + step) * stride
    suffix = (frame - header) * stride
    prove("append suffix ends exactly at new image end", append, And(dest >= 0, dest + suffix == end))
    source = Array("input_frame", IntSort(), BitVecSort(8))
    prior = Array("prior_result", IntSort(), BitVecSort(8))
    # std::copy writes [dest,end). The separate header contains input [0,p).
    p = header * stride
    tail_pos = end - suffix + (i - p)
    after = If(And(tail_pos >= dest, tail_pos < end), Select(source, p + tail_pos - dest), Select(prior, tail_pos))
    reconstructed = If(i < p, Select(source, i), after)
    prove("reconstructed previous BGRA byte", append + [0 <= i, i < frame * stride],
          reconstructed == Select(source, i))
    gray, budget, cap, needed = Ints("gray budget cap needed")
    prove("legacy initial admission", [gray > 0, budget >= 0],
          And(4 * gray <= budget / 2, gray <= (budget - 8 * gray) / 2) == (10 * gray <= budget))
    available = budget - 6 * gray
    grow = If(cap > available - cap, available, 2 * cap)
    reserve = If(needed > grow, needed, grow)
    prove("admitted result capacity", [gray > 0, cap >= 0, cap < needed, needed <= available],
          And(needed <= reserve, reserve + 6 * gray <= budget))
    score, diff = Ints("score diff")
    prove("zero error iff every compared byte matches (inductive step)", [score >= 0, -255 <= diff, diff <= 255],
          (score + diff * diff == 0) == And(score == 0, diff == 0))
    prove("integer row sum and binary64 exact-integer range",
          [w > 0, h > 0, w <= (2**32 - 1) // 65025, w * h <= 2**53 // 65025],
          And(w * 65025 <= 2**32 - 1, w * h * 65025 <= 2**53))
    # MediaFrame.cpp converts -(stride+1) before adding one as size_t.
    signed = Ints("signed_stride")[0]
    prove("negative ptrdiff magnitude has no signed overflow", [-2**63 <= signed, signed < 0],
          And(0 <= -(signed + 1), -(signed + 1) <= 2**63 - 1,
              -(signed + 1) + 1 == -signed, -signed <= 2**64 - 1))
    allocation, offset, size_bytes, first, active_bytes, rows, row = Ints(
        "allocation plane_offset plane_size first_row active_bytes rows row")
    last_distance = (rows - 1) * stride
    within = [0 <= offset, offset + size_bytes <= allocation, allocation <= 2**64 - 1,
              stride >= 0, size_bytes > 0, first >= 0, active_bytes > 0,
              first + active_bytes <= size_bytes, rows > 0, 0 <= row, row < rows,
              last_distance <= 2**64 - 1]
    for direction in (1, -1):
        distance_ok = (last_distance <= size_bytes - first - active_bytes if direction == 1
                       else last_distance <= first)
        row_start = first + direction * row * stride
        prove(f"every accepted frame row is inside its allocation, direction {direction}", within + [distance_ok],
              And(row_start >= 0, row_start + active_bytes <= size_bytes,
                  offset + row_start + active_bytes <= allocation, row * stride <= 2**64 - 1))
    # Branches in FrameQueue all run under its one mutex. Drop/read operations
    # repeatedly use the same pop step. I/O, notification and scheduling are external.
    size, head, capacity = Ints("size head capacity")
    ring = [capacity >= 1, capacity <= 1024, head >= 0, head < capacity, size >= 0, size <= capacity]
    prove("frame queue pop", ring + [size > 0], And((head + 1) % capacity < capacity, size - 1 >= 0))
    after_drop = If(size == capacity, size - 1, size)
    head_after = If(size == capacity, (head + 1) % capacity, head)
    index = (head_after + after_drop) % capacity
    prove("frame queue push", ring, And(index >= 0, index < capacity, after_drop + 1 <= capacity))
    # submitted equals consumed + oldest drops + forced close drops + queued,
    # modulo 2^64 even after a diagnostic counter wraps. All steps hold the mutex.
    submitted, consumed, oldest, discarded = Ints("submitted consumed oldest discarded")
    count_mod = 2**64
    conserved = (submitted - consumed - oldest - discarded - size) % count_mod == 0
    drop_on_push = If(size == capacity, 1, 0)
    returned = If(size > 0, 1, 0)
    prove("queue accounting through push, read, takeLatest and close", ring + [conserved], And(
        (submitted + 1 - consumed - oldest - drop_on_push - discarded - (size + 1 - drop_on_push)) % count_mod == 0,
        (submitted - (consumed + returned) - oldest - discarded - (size - returned)) % count_mod == 0,
        (submitted - (consumed + returned) - (oldest + size - returned) - discarded) % count_mod == 0,
        (submitted - consumed - oldest - (discarded + size)) % count_mod == 0))
    # -1 represents an empty optional. Nonnegative identities stand for distinct
    # full terminal values (reason, nativeCode, detail), independent of content.
    initial_reason, supplied, later = Ints("initial_reason supplied later")
    reason = If(initial_reason == -1, supplied, initial_reason)
    after_close = If(Bool("abandon"), 0, size)
    after_repeat = If(Bool("abandon_again"), 0, after_close)
    prove("repeated close retains first reason and can only release queued frames",
          ring + [initial_reason >= -1, supplied >= 0, later >= 0],
          And(reason >= 0, If(reason == -1, later, reason) == reason,
              Implies(initial_reason >= 0, reason == initial_reason),
              0 <= after_repeat, after_repeat <= after_close, after_close <= size))
    used, request = Ints("used request")
    prove("successful pool budget CAS", [0 <= used, used <= budget, budget <= 2**64 - 1,
                                         request >= 0, request <= budget - used], used + request <= budget)
    active, length, erased = Ints("active length erased")
    prefix = [0 <= active, active <= length]
    prove("erase preserves active prefix cardinality", prefix + [0 <= erased, erased < length],
          And(active - If(erased < active, 1, 0) >= 0, active - If(erased < active, 1, 0) <= length - 1))
    prove("undo and redo preserve prefix bounds", prefix, And(Implies(active > 0, active - 1 >= 0),
                                                            Implies(active < length, active + 1 <= length)))
    next_id, observed = BitVec("next_id", 64), BitVec("observed", 64)
    zero = BitVecVal(0, 64)
    allocated = If(next_id == zero, zero, next_id + 1)
    prove("history and annotation next ID grows or exhausts", [], Or(allocated == zero, UGT(allocated, next_id)))
    prove("zero sentinel remains exhausted", [next_id == zero], allocated == zero)
    observed_next = If(And(next_id != zero, Not(ULT(observed, next_id))), observed + 1, next_id)
    prove("observe never reissues a previously allocated annotation ID", [],
          Or(observed_next == zero, And(Not(ULT(observed_next, next_id)), UGT(observed_next, observed))))
    # One logical axis, after verified binding and rounding. right is exclusive.
    # The fitted window fits the work area. Platform presentation is external.
    left, right, extent, desired, alternative = Ints("left right extent desired alternative")
    maximum = right - extent
    placed = If(desired < left, left, If(desired > maximum, maximum, desired))
    distance = lambda a, b: If(a < b, b - a, a - b)
    prove("work area clamp is the nearest legal initial image position",
          [extent > 0, extent <= right - left, left <= alternative, alternative <= maximum],
          And(left <= placed, placed + extent <= right,
              Implies(And(left <= desired, desired <= maximum), placed == desired),
              distance(placed, desired) <= distance(alternative, desired)))

    # The four outside rectangles each separate the selection on one axis.
    # Inward rounding can only shrink the candidate.
    blocked_start, blocked_end, inner_start, inner_end, pixel = Ints(
        "blocked_start blocked_end inner_start inner_end pixel")
    aligned = [blocked_start < blocked_end, inner_start <= pixel, pixel < inner_end]
    prove("outside integer panel pixels never intersect the capture halo", aligned,
          Implies(Or(inner_end <= blocked_start, inner_start >= blocked_end),
                  Or(pixel < blocked_start, pixel >= blocked_end)))

    # VideoMp4's half-open D3D11 source box is copied to (0, 0). Map
    # returns a row pitch no smaller than the requested active pixel row.
    crop_x, crop_y, crop_w, crop_h, column, scan, bpp = Ints("crop_x crop_y crop_w crop_h column scan bpp")
    crop = [crop_x >= 0, crop_y >= 0, crop_w > 0, crop_h > 0, crop_x + crop_w <= w, crop_y + crop_h <= h,
            0 <= column, column < crop_w, 0 <= scan, scan < crop_h]
    prove("DXGI crop source and Media Foundation reversed row",
          crop, And(crop_x + column < w, crop_y + scan < h,
                    0 <= crop_h - scan - 1, crop_h - scan - 1 < crop_h,
                    crop_h - (crop_h - scan - 1) - 1 == scan))
    prove("DXGI mapped crop row consumes only active bytes",
          crop + [Or(bpp == 4, bpp == 8), stride >= crop_w * bpp, 0 <= channel, channel < bpp],
          And(column * bpp + channel < stride, (crop_h - scan - 1) * crop_w * bpp + column * bpp + channel < crop_h * crop_w * bpp))

    # The Rust receiver drains only ready FIFO chunks. The next read starts
    # after the successful prefix; END is distinct and cannot publish it.
    used, pending, chunk_at = Ints("used pending chunk_at")
    copied = If(capacity - used < pending, capacity - used, pending)
    prove("batched read preserves capacity and split position", [0 <= used, used < capacity, capacity <= 512 * 1024, pending > 0],
          And(copied > 0, used + copied <= capacity, 0 <= pending - copied,
              (chunk_at + copied) + (pending - copied) == chunk_at + pending,
              Implies(used + copied < capacity, pending == copied)))
    incoming, remaining, reserved = Ints("incoming remaining reserved")
    prove("successful receive write releases exactly the written reservation",
          [0 < incoming, incoming <= remaining, remaining <= reserved, reserved <= 2**64 - 1],
          And(0 <= remaining - incoming, remaining - incoming <= reserved - incoming,
              reserved - incoming <= reserved))


if __name__ == "__main__":
    main()
