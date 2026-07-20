/**
 * Mode B: load-time in-memory generation for a long-running crypto host.
 *
 * Link against libgtable (and libsecp256k1). Call once during process init;
 * keep the buffers for the process lifetime. Startup wait is expected and OK
 * for services that run for a long time afterward.
 */

#include "gtable.h"

#include <chrono>
#include <cstdio>

int main() {
    gtable_options opt{};
    opt.threads = 0; // hardware concurrency
    opt.want_x = 1;
    opt.want_y = 1;
    opt.n = 0; // full 2^20 table

    std::printf("Mode B: generating G-tables into memory at load...\n");
    std::printf("(This may take a while; suitable for long-running processes.)\n");

    gtable table{};
    auto t0 = std::chrono::steady_clock::now();
    int rc = gtable_generate(&table, &opt);
    auto t1 = std::chrono::steady_clock::now();

    if (rc != GTABLE_OK) {
        std::fprintf(stderr, "gtable_generate failed: %s\n", gtable_strerror(rc));
        return 1;
    }

    rc = gtable_verify_generator(&table);
    if (rc != GTABLE_OK) {
        std::fprintf(stderr, "verify failed: %s\n", gtable_strerror(rc));
        gtable_free(&table);
        return 1;
    }

    double sec = std::chrono::duration<double>(t1 - t0).count();
    std::printf("Ready in %.2f s  n=%zu  x=%p  y=%p\n", sec, table.n,
                static_cast<void *>(table.x), static_cast<void *>(table.y));
    std::printf("Index 0 is generator G; host may now use table.x / table.y.\n");

    // Long-running program would keep `table` here and free on shutdown.
    gtable_free(&table);
    return 0;
}
