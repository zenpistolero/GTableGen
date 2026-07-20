#pragma once

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Number of points in a full G-table: 1G .. 2^20 G. */
#define GTABLE_NUM_POINTS (1u << 20)

/** Bytes per affine coordinate (secp256k1 field element, big-endian). */
#define GTABLE_POINT_SIZE 32

/** Expected file size for one full coordinate table (32 MiB). */
#define GTABLE_FILE_BYTES ((size_t)GTABLE_NUM_POINTS * GTABLE_POINT_SIZE)

/* ---- error codes (0 = success) ---- */
#define GTABLE_OK                 0
#define GTABLE_ERR_ARG           -1
#define GTABLE_ERR_ALLOC         -2
#define GTABLE_ERR_SECP          -3
#define GTABLE_ERR_IO            -4
#define GTABLE_ERR_VERIFY        -5
#define GTABLE_ERR_SIZE          -6

/**
 * In-memory G-table: separate affine X and Y buffers.
 * Layout matches historical gtable_x.bin / gtable_y.bin:
 *   index i holds coordinates of (i+1)*G for i in [0, n),
 *   encoded as the chunk/value scheme used by the original generator
 *   (continuous scalars 1 .. n with n == GTABLE_NUM_POINTS by default).
 */
typedef struct gtable {
    uint8_t *x; /* n * GTABLE_POINT_SIZE, or NULL if not requested */
    uint8_t *y; /* n * GTABLE_POINT_SIZE, or NULL if not requested */
    size_t   n; /* number of points (usually GTABLE_NUM_POINTS) */
} gtable;

typedef struct gtable_options {
    int    threads; /* 0 = hardware_concurrency (at least 1) */
    int    want_x;  /* non-zero to allocate/fill x */
    int    want_y;  /* non-zero to allocate/fill y */
    size_t n;       /* 0 = GTABLE_NUM_POINTS; must be >= 1 and <= GTABLE_NUM_POINTS */
} gtable_options;

/**
 * Allocate and fill a G-table in memory (Mode B / shared core).
 * Caller owns memory; free with gtable_free().
 * Returns GTABLE_OK or a negative GTABLE_ERR_*.
 *
 * UX recommendation: before calling this (especially with a full 2^20 table),
 * show a clear on-screen message such as:
 *   "Computing G-tables — this may take a moment..."
 * A full generate can take several seconds and allocates ~64 MiB; silent waits
 * look like a hang. Suitable for long-running hosts that pay the cost once at load.
 */
int gtable_generate(gtable *out, const gtable_options *opt);

/**
 * Write raw coordinate files (Mode A). path_x / path_y may be NULL to skip.
 * Existing files are overwritten. Format: n * 32 raw bytes, no header.
 */
int gtable_save(const gtable *t, const char *path_x, const char *path_y);

/**
 * Load raw coordinate files into a new gtable (allocates).
 * Pass NULL for path_x or path_y to skip that coordinate.
 * File size must be a multiple of 32 and match between X and Y if both set.
 */
int gtable_load(gtable *out, const char *path_x, const char *path_y);

/** Free buffers owned by t and zero the struct. Safe on empty/zeroed gtable. */
void gtable_free(gtable *t);

/**
 * Verify index 0 equals the well-known secp256k1 generator G (when present).
 * Also checks n > 0 and that at least one of x/y is non-NULL.
 * Returns GTABLE_OK or GTABLE_ERR_VERIFY / GTABLE_ERR_ARG.
 */
int gtable_verify_generator(const gtable *t);

/** Human-readable error string for a GTABLE_* code. */
const char *gtable_strerror(int err);

#ifdef __cplusplus
}
#endif
