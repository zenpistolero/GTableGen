#include "gtable.h"

#include <secp256k1.h>

#include <atomic>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <vector>

namespace {

void write_scalar_be(uint8_t scalar[32], uint64_t value) {
    std::memset(scalar, 0, 32);
    for (int i = 31; i >= 0 && value != 0; --i) {
        scalar[i] = static_cast<uint8_t>(value & 0xFFu);
        value >>= 8;
    }
}

/** Historical index layout: idx -> scalar k = idx + 1 (continuous 1 .. n). */
uint64_t index_to_scalar(size_t idx) {
    // Original code: value = (idx % 65536) + 1, chunk = idx / 65536
    // total = chunk * 65536 + value  ==  idx + 1  for all idx in range.
    return static_cast<uint64_t>(idx) + 1ull;
}

int resolve_threads(int requested) {
    if (requested > 0) {
        return requested;
    }
    unsigned hc = std::thread::hardware_concurrency();
    return hc == 0 ? 1 : static_cast<int>(hc);
}

struct RangeJob {
    size_t start;
    size_t end;
};

void generate_range(uint8_t *table_x,
                    uint8_t *table_y,
                    size_t start_idx,
                    size_t end_idx,
                    std::atomic<int> *error_flag) {
    if (start_idx >= end_idx) {
        return;
    }
    if (error_flag->load(std::memory_order_relaxed) != 0) {
        return;
    }

    // Each thread owns its context (secp256k1 contexts are not safe for concurrent writes).
    secp256k1_context *ctx = secp256k1_context_create(SECP256K1_CONTEXT_NONE);
    if (!ctx) {
        error_flag->store(GTABLE_ERR_SECP, std::memory_order_relaxed);
        return;
    }

    uint8_t scalar[32];
    uint8_t one[32];
    write_scalar_be(one, 1);

    secp256k1_pubkey pub;
    write_scalar_be(scalar, index_to_scalar(start_idx));
    if (!secp256k1_ec_pubkey_create(ctx, &pub, scalar)) {
        secp256k1_context_destroy(ctx);
        error_flag->store(GTABLE_ERR_SECP, std::memory_order_relaxed);
        return;
    }

    uint8_t serialized[65];
    for (size_t idx = start_idx; idx < end_idx; ++idx) {
        if (error_flag->load(std::memory_order_relaxed) != 0) {
            break;
        }

        size_t len = 65;
        if (!secp256k1_ec_pubkey_serialize(ctx, serialized, &len, &pub,
                                          SECP256K1_EC_UNCOMPRESSED) ||
            len != 65) {
            error_flag->store(GTABLE_ERR_SECP, std::memory_order_relaxed);
            break;
        }

        // Uncompressed: 0x04 || X(32) || Y(32)
        if (table_x) {
            std::memcpy(table_x + idx * GTABLE_POINT_SIZE, serialized + 1, GTABLE_POINT_SIZE);
        }
        if (table_y) {
            std::memcpy(table_y + idx * GTABLE_POINT_SIZE, serialized + 33, GTABLE_POINT_SIZE);
        }

        if (idx + 1 < end_idx) {
            // Next point = current + G (incremental; far cheaper than full scalar mult).
            if (!secp256k1_ec_pubkey_tweak_add(ctx, &pub, one)) {
                error_flag->store(GTABLE_ERR_SECP, std::memory_order_relaxed);
                break;
            }
        }
    }

    secp256k1_context_destroy(ctx);
}

} // namespace

extern "C" int gtable_generate(gtable *out, const gtable_options *opt) {
    if (!out || !opt) {
        return GTABLE_ERR_ARG;
    }
    if (!opt->want_x && !opt->want_y) {
        return GTABLE_ERR_ARG;
    }

    size_t n = opt->n == 0 ? GTABLE_NUM_POINTS : opt->n;
    if (n < 1 || n > GTABLE_NUM_POINTS) {
        return GTABLE_ERR_ARG;
    }

    std::memset(out, 0, sizeof(*out));
    out->n = n;

    if (opt->want_x) {
        out->x = static_cast<uint8_t *>(std::calloc(n, GTABLE_POINT_SIZE));
        if (!out->x) {
            gtable_free(out);
            return GTABLE_ERR_ALLOC;
        }
    }
    if (opt->want_y) {
        out->y = static_cast<uint8_t *>(std::calloc(n, GTABLE_POINT_SIZE));
        if (!out->y) {
            gtable_free(out);
            return GTABLE_ERR_ALLOC;
        }
    }

    const int num_threads = resolve_threads(opt->threads);
    const size_t points_per_thread = (n + static_cast<size_t>(num_threads) - 1) /
                                     static_cast<size_t>(num_threads);

    std::atomic<int> error_flag{GTABLE_OK};
    std::vector<std::thread> threads;
    threads.reserve(static_cast<size_t>(num_threads));

    for (int i = 0; i < num_threads; ++i) {
        size_t start = static_cast<size_t>(i) * points_per_thread;
        if (start >= n) {
            break;
        }
        size_t end = start + points_per_thread;
        if (end > n) {
            end = n;
        }
        threads.emplace_back(generate_range, out->x, out->y, start, end, &error_flag);
    }

    for (auto &t : threads) {
        t.join();
    }

    int err = error_flag.load(std::memory_order_relaxed);
    if (err != GTABLE_OK) {
        gtable_free(out);
        return err;
    }
    return GTABLE_OK;
}

extern "C" void gtable_free(gtable *t) {
    if (!t) {
        return;
    }
    std::free(t->x);
    std::free(t->y);
    t->x = nullptr;
    t->y = nullptr;
    t->n = 0;
}

extern "C" const char *gtable_strerror(int err) {
    switch (err) {
    case GTABLE_OK:
        return "ok";
    case GTABLE_ERR_ARG:
        return "invalid argument";
    case GTABLE_ERR_ALLOC:
        return "memory allocation failed";
    case GTABLE_ERR_SECP:
        return "secp256k1 operation failed";
    case GTABLE_ERR_IO:
        return "I/O error";
    case GTABLE_ERR_VERIFY:
        return "generator verification failed";
    case GTABLE_ERR_SIZE:
        return "unexpected file or buffer size";
    default:
        return "unknown error";
    }
}
