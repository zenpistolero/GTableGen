#include "gtable.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {

long long file_size_bytes(FILE *f) {
    if (std::fseek(f, 0, SEEK_END) != 0) {
        return -1;
    }
    long long sz = std::ftell(f);
    if (sz < 0) {
        return -1;
    }
    if (std::fseek(f, 0, SEEK_SET) != 0) {
        return -1;
    }
    return sz;
}

int write_blob(const char *path, const uint8_t *data, size_t nbytes) {
    if (!path || !data) {
        return GTABLE_ERR_ARG;
    }
    FILE *f = std::fopen(path, "wb");
    if (!f) {
        return GTABLE_ERR_IO;
    }
    size_t written = std::fwrite(data, 1, nbytes, f);
    int close_rc = std::fclose(f);
    if (written != nbytes || close_rc != 0) {
        return GTABLE_ERR_IO;
    }
    return GTABLE_OK;
}

int read_blob(const char *path, uint8_t **out_data, size_t *out_nbytes) {
    if (!path || !out_data || !out_nbytes) {
        return GTABLE_ERR_ARG;
    }
    *out_data = nullptr;
    *out_nbytes = 0;

    FILE *f = std::fopen(path, "rb");
    if (!f) {
        return GTABLE_ERR_IO;
    }
    long long sz = file_size_bytes(f);
    if (sz < 0 || (sz % GTABLE_POINT_SIZE) != 0) {
        std::fclose(f);
        return GTABLE_ERR_SIZE;
    }
    size_t nbytes = static_cast<size_t>(sz);
    uint8_t *buf = static_cast<uint8_t *>(std::malloc(nbytes ? nbytes : 1));
    if (!buf) {
        std::fclose(f);
        return GTABLE_ERR_ALLOC;
    }
    size_t got = std::fread(buf, 1, nbytes, f);
    std::fclose(f);
    if (got != nbytes) {
        std::free(buf);
        return GTABLE_ERR_IO;
    }
    *out_data = buf;
    *out_nbytes = nbytes;
    return GTABLE_OK;
}

} // namespace

extern "C" int gtable_save(const gtable *t, const char *path_x, const char *path_y) {
    if (!t || t->n == 0) {
        return GTABLE_ERR_ARG;
    }
    if (!path_x && !path_y) {
        return GTABLE_ERR_ARG;
    }

    const size_t nbytes = t->n * GTABLE_POINT_SIZE;
    if (path_x) {
        if (!t->x) {
            return GTABLE_ERR_ARG;
        }
        int rc = write_blob(path_x, t->x, nbytes);
        if (rc != GTABLE_OK) {
            return rc;
        }
    }
    if (path_y) {
        if (!t->y) {
            return GTABLE_ERR_ARG;
        }
        int rc = write_blob(path_y, t->y, nbytes);
        if (rc != GTABLE_OK) {
            return rc;
        }
    }
    return GTABLE_OK;
}

extern "C" int gtable_load(gtable *out, const char *path_x, const char *path_y) {
    if (!out || (!path_x && !path_y)) {
        return GTABLE_ERR_ARG;
    }
    std::memset(out, 0, sizeof(*out));

    uint8_t *x = nullptr;
    uint8_t *y = nullptr;
    size_t nx = 0;
    size_t ny = 0;

    if (path_x) {
        int rc = read_blob(path_x, &x, &nx);
        if (rc != GTABLE_OK) {
            return rc;
        }
    }
    if (path_y) {
        int rc = read_blob(path_y, &y, &ny);
        if (rc != GTABLE_OK) {
            std::free(x);
            return rc;
        }
    }

    size_t n = 0;
    if (path_x && path_y) {
        if (nx != ny) {
            std::free(x);
            std::free(y);
            return GTABLE_ERR_SIZE;
        }
        n = nx / GTABLE_POINT_SIZE;
    } else if (path_x) {
        n = nx / GTABLE_POINT_SIZE;
    } else {
        n = ny / GTABLE_POINT_SIZE;
    }

    if (n == 0) {
        std::free(x);
        std::free(y);
        return GTABLE_ERR_SIZE;
    }

    out->x = x;
    out->y = y;
    out->n = n;
    return GTABLE_OK;
}
