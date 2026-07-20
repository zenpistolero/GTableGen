/**
 * Mode A: offline G-table file generator.
 * Builds tables in memory (shared core), verifies G, writes gtable_x.bin / gtable_y.bin.
 */

#include "gtable.h"

#include <chrono>
#include <cstdio>
#include <cstring>
#include <string>

namespace {

void print_usage(const char *argv0) {
    std::printf(
        "Usage: %s [options]\n"
        "\n"
        "Generate secp256k1 G-tables (affine kG for k=1..2^20) and write binary files.\n"
        "\n"
        "Options:\n"
        "  --out-dir DIR     Output directory (default: current directory)\n"
        "  --threads N       Worker threads (default: hardware concurrency)\n"
        "  --x-only          Write only gtable_x.bin\n"
        "  --y-only          Write only gtable_y.bin\n"
        "  --no-verify       Skip generator-point check after generate\n"
        "  --points N        Generate N points instead of 2^20 (debug; N<=2^20)\n"
        "  -h, --help        Show this help\n"
        "\n"
        "Output format: raw file of N*32 bytes per coordinate table (no header).\n"
        "Each coordinate is a 32-byte big-endian field element (historical bins).\n",
        argv0);
}

std::string join_path(const std::string &dir, const char *name) {
    if (dir.empty() || dir == ".") {
        return name;
    }
    char sep = '\\';
    if (dir.back() == '/' || dir.back() == '\\') {
        return dir + name;
    }
    return dir + sep + name;
}

} // namespace

int main(int argc, char **argv) {
    std::string out_dir = ".";
    int threads = 0;
    int want_x = 1;
    int want_y = 1;
    int do_verify = 1;
    size_t n_points = 0; // 0 => full table

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "-h") == 0 || std::strcmp(argv[i], "--help") == 0) {
            print_usage(argv[0]);
            return 0;
        }
        if (std::strcmp(argv[i], "--out-dir") == 0) {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Missing value for --out-dir\n");
                return 1;
            }
            out_dir = argv[++i];
            continue;
        }
        if (std::strcmp(argv[i], "--threads") == 0) {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Missing value for --threads\n");
                return 1;
            }
            threads = std::atoi(argv[++i]);
            if (threads < 0) {
                std::fprintf(stderr, "Invalid --threads\n");
                return 1;
            }
            continue;
        }
        if (std::strcmp(argv[i], "--x-only") == 0) {
            want_x = 1;
            want_y = 0;
            continue;
        }
        if (std::strcmp(argv[i], "--y-only") == 0) {
            want_x = 0;
            want_y = 1;
            continue;
        }
        if (std::strcmp(argv[i], "--no-verify") == 0) {
            do_verify = 0;
            continue;
        }
        if (std::strcmp(argv[i], "--points") == 0) {
            if (i + 1 >= argc) {
                std::fprintf(stderr, "Missing value for --points\n");
                return 1;
            }
            long long v = std::atoll(argv[++i]);
            if (v < 1 || v > static_cast<long long>(GTABLE_NUM_POINTS)) {
                std::fprintf(stderr, "--points must be in 1..%u\n", GTABLE_NUM_POINTS);
                return 1;
            }
            n_points = static_cast<size_t>(v);
            continue;
        }
        std::fprintf(stderr, "Unknown argument: %s\n", argv[i]);
        print_usage(argv[0]);
        return 1;
    }

    gtable_options opt{};
    opt.threads = threads;
    opt.want_x = want_x;
    opt.want_y = want_y;
    opt.n = n_points;

    const size_t effective_n = n_points == 0 ? GTABLE_NUM_POINTS : n_points;
    std::printf("Generating G-table: %zu points, want_x=%d want_y=%d threads=%s\n",
                effective_n, want_x, want_y,
                threads == 0 ? "auto" : std::to_string(threads).c_str());

    gtable table{};
    auto t0 = std::chrono::steady_clock::now();
    int rc = gtable_generate(&table, &opt);
    auto t1 = std::chrono::steady_clock::now();
    if (rc != GTABLE_OK) {
        std::fprintf(stderr, "gtable_generate failed: %s (%d)\n", gtable_strerror(rc), rc);
        return 1;
    }

    double sec = std::chrono::duration<double>(t1 - t0).count();
    std::printf("Generated in %.2f s\n", sec);

    if (do_verify) {
        rc = gtable_verify_generator(&table);
        if (rc != GTABLE_OK) {
            std::fprintf(stderr, "gtable_verify_generator failed: %s (%d)\n", gtable_strerror(rc),
                         rc);
            gtable_free(&table);
            return 1;
        }
        std::printf("Verified: index 0 matches generator G\n");
    }

    const std::string path_x = join_path(out_dir, "gtable_x.bin");
    const std::string path_y = join_path(out_dir, "gtable_y.bin");
    rc = gtable_save(&table, want_x ? path_x.c_str() : nullptr, want_y ? path_y.c_str() : nullptr);
    if (rc != GTABLE_OK) {
        std::fprintf(stderr, "gtable_save failed: %s (%d)\n", gtable_strerror(rc), rc);
        gtable_free(&table);
        return 1;
    }

    const unsigned mb =
        static_cast<unsigned>((table.n * GTABLE_POINT_SIZE) / (1024u * 1024u));
    std::printf("Wrote:");
    if (want_x) {
        std::printf(" %s", path_x.c_str());
    }
    if (want_y) {
        std::printf(" %s", path_y.c_str());
    }
    std::printf("\n");
    std::printf("G-tables: (%u MB each when full-size)\n", mb == 0 ? 0 : mb);
    std::printf("  Format: Affine coordinates (x and y stored separately)\n");
    std::printf("    Size: %zu points\n", table.n);
    std::printf(" Storage: %d bytes per coordinate\n", GTABLE_POINT_SIZE);
    std::printf("   Range: Points from 1G to %zuG\n", table.n);

    gtable_free(&table);
    return 0;
}
