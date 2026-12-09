#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <screen/screen.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

static FILE *log_file;

#define LOG(...) do { \
    fprintf(stdout, __VA_ARGS__); \
    if (log_file != NULL) { fprintf(log_file, __VA_ARGS__); fflush(log_file); } \
    fflush(stdout); \
} while (0)

static const char **glyph(char c) {
    static const char *a[7] = {"01110", "10001", "10001", "11111", "10001", "10001", "10001"};
    static const char *b[7] = {"11110", "10001", "10001", "11110", "10001", "10001", "11110"};
    static const char *e[7] = {"11111", "10000", "10000", "11110", "10000", "10000", "11111"};
    static const char *i[7] = {"11111", "00100", "00100", "00100", "00100", "00100", "11111"};
    static const char *k[7] = {"10001", "10010", "10100", "11000", "10100", "10010", "10001"};
    static const char *o[7] = {"01110", "10001", "10001", "10001", "10001", "10001", "01110"};
    static const char *r[7] = {"11110", "10001", "10001", "11110", "10100", "10010", "10001"};
    static const char *t[7] = {"11111", "00100", "00100", "00100", "00100", "00100", "00100"};
    static const char *seven[7] = {"11111", "00001", "00010", "00100", "01000", "01000", "01000"};
    switch (c) {
        case 'A': return a;
        case 'B': return b;
        case 'E': return e;
        case 'I': return i;
        case 'K': return k;
        case 'O': return o;
        case 'R': return r;
        case 'T': return t;
        case '7': return seven;
        default: return NULL;
    }
}

static void put_pixel(unsigned char *pixels, int stride, int x, int y,
                      unsigned char r, unsigned char g, unsigned char b) {
    unsigned char *p = pixels + y * stride + x * 4;
    p[0] = r;
    p[1] = g;
    p[2] = b;
    p[3] = 255;
}

static void draw_probe(unsigned char *pixels, int stride, int width, int height,
                       int abi_ok) {
    const char *label = abi_ok ? "A7 ABI" : "A7 ERR";
    const int bg_r = abi_ok ? 20 : 130;
    const int bg_g = abi_ok ? 55 : 32;
    const int bg_b = abi_ok ? 125 : 32;
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            put_pixel(pixels, stride, x, y, (unsigned char)bg_r,
                      (unsigned char)bg_g, (unsigned char)bg_b);
        }
    }

    int scale = width / ((int)strlen(label) * 6);
    if (height / 9 < scale) scale = height / 9;
    if (scale < 1) scale = 1;
    const int text_width = ((int)strlen(label) * 6 - 1) * scale;
    const int start_x = (width - text_width) / 2;
    const int start_y = (height - 7 * scale) / 2;

    for (int i = 0; label[i] != '\0'; ++i) {
        const char **rows = glyph(label[i]);
        if (rows == NULL) continue;
        const int origin_x = start_x + i * 6 * scale;
        for (int gy = 0; gy < 7; ++gy) {
            for (int gx = 0; gx < 5; ++gx) {
                if (rows[gy][gx] != '1') continue;
                for (int dy = 0; dy < scale; ++dy) {
                    for (int dx = 0; dx < scale; ++dx) {
                        const int x = origin_x + gx * scale + dx;
                        const int y = start_y + gy * scale + dy;
                        if (x >= 0 && x < width && y >= 0 && y < height)
                            put_pixel(pixels, stride, x, y, 255, 255, 255);
                    }
                }
            }
        }
    }
}

struct sync_probe {
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    int ready;
    int worker_status;
};

static void *sync_worker(void *arg) {
    struct sync_probe *probe = (struct sync_probe *)arg;
    usleep(20000);
    int rc = pthread_mutex_lock(&probe->mutex);
    if (rc != 0) {
        probe->worker_status = rc;
        return NULL;
    }
    probe->ready = 1;
    rc = pthread_cond_signal(&probe->cond);
    int unlock_rc = pthread_mutex_unlock(&probe->mutex);
    probe->worker_status = rc != 0 ? rc : unlock_rc;
    return NULL;
}

static int test_monotonic_clock(void) {
    struct timespec now;
    int rc = clock_gettime(CLOCK_MONOTONIC, &now);
    LOG("clock_gettime(CLOCK_MONOTONIC): rc=%d sec=%ld nsec=%ld%s\n",
        rc, rc == 0 ? (long)now.tv_sec : 0L,
        rc == 0 ? now.tv_nsec : 0L,
        rc == 0 ? "" : " FAILED");
    return rc == 0;
}

static int test_memory_protection(void) {
    long page_size = sysconf(_SC_PAGESIZE);
    if (page_size <= 0) page_size = 4096;
    void *memory = mmap(NULL, (size_t)page_size, PROT_READ | PROT_WRITE,
                        MAP_PRIVATE | MAP_ANON, -1, 0);
    if (memory == MAP_FAILED) {
        LOG("mmap failed errno=%d (%s)\n", errno, strerror(errno));
        return 0;
    }
    volatile unsigned char *byte = (volatile unsigned char *)memory;
    *byte = 0x5a;
    int protect_rc = mprotect(memory, (size_t)page_size, PROT_READ);
    int ok = protect_rc == 0 && *byte == 0x5a;
    LOG("mmap/mprotect read-only: page=%ld protect_rc=%d value=0x%02x%s\n",
        page_size, protect_rc, *byte, ok ? "" : " FAILED");
    if (protect_rc != 0) LOG("mprotect errno=%d (%s)\n", errno, strerror(errno));
    if (protect_rc == 0 && mprotect(memory, (size_t)page_size, PROT_READ | PROT_WRITE) != 0) {
        LOG("mprotect restore failed errno=%d (%s)\n", errno, strerror(errno));
        ok = 0;
    }
    int unmap_rc = munmap(memory, (size_t)page_size);
    if (unmap_rc != 0) {
        LOG("munmap failed errno=%d (%s)\n", errno, strerror(errno));
        ok = 0;
    }
    return ok;
}

static int test_dynamic_loader(void) {
    void *handle = dlopen("libscreen.so.1", RTLD_NOW);
    if (handle == NULL) {
        LOG("dlopen(libscreen.so.1) failed: %s\n", dlerror());
        return 0;
    }
    dlerror();
    void *symbol = dlsym(handle, "screen_create_context");
    const char *error = dlerror();
    int ok = symbol != NULL && error == NULL;
    LOG("dlopen/dlsym libscreen.so.1: symbol=%p%s%s\n", symbol,
        ok ? "" : " FAILED: ", ok ? "" : (error != NULL ? error : "symbol missing"));
    dlclose(handle);
    return ok;
}

static int test_timed_rwlock(void) {
    pthread_rwlock_t lock;
    int rc = pthread_rwlock_init(&lock, NULL);
    if (rc != 0) {
        LOG("pthread_rwlock_init failed rc=%d (%s)\n", rc, strerror(rc));
        return 0;
    }
    struct timespec deadline;
    int ok = clock_gettime(CLOCK_REALTIME, &deadline) == 0;
    if (ok) {
        deadline.tv_sec += 2;
        rc = pthread_rwlock_timedwrlock(&lock, &deadline);
        ok = rc == 0;
        if (rc == 0) pthread_rwlock_unlock(&lock);
    } else {
        rc = errno;
    }
    LOG("pthread_rwlock_timedwrlock: rc=%d%s\n", rc, ok ? "" : " FAILED");
    int destroy_rc = pthread_rwlock_destroy(&lock);
    if (destroy_rc != 0) {
        LOG("pthread_rwlock_destroy failed rc=%d (%s)\n",
            destroy_rc, strerror(destroy_rc));
        ok = 0;
    }
    return ok;
}

static int test_pthread_condition(void) {
    struct sync_probe probe;
    memset(&probe, 0, sizeof(probe));
    int rc = pthread_mutex_init(&probe.mutex, NULL);
    if (rc != 0) {
        LOG("pthread_mutex_init failed rc=%d (%s)\n", rc, strerror(rc));
        return 0;
    }

    pthread_condattr_t attr;
    rc = pthread_condattr_init(&attr);
    int attr_initialized = rc == 0;
    if (rc == 0) rc = pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    if (rc == 0) rc = pthread_cond_init(&probe.cond, &attr);
    if (attr_initialized) pthread_condattr_destroy(&attr);
    if (rc != 0) {
        LOG("pthread condition monotonic setup failed rc=%d (%s)\n",
            rc, strerror(rc));
        pthread_mutex_destroy(&probe.mutex);
        return 0;
    }

    int ok = 1;
    rc = pthread_mutex_lock(&probe.mutex);
    if (rc == 0) {
        struct timespec deadline;
        if (clock_gettime(CLOCK_MONOTONIC, &deadline) != 0) {
            rc = errno;
        } else {
            deadline.tv_nsec += 20000000L;
            if (deadline.tv_nsec >= 1000000000L) {
                ++deadline.tv_sec;
                deadline.tv_nsec -= 1000000000L;
            }
            rc = pthread_cond_timedwait(&probe.cond, &probe.mutex, &deadline);
            if (rc != ETIMEDOUT) ok = 0;
        }
        pthread_mutex_unlock(&probe.mutex);
    } else {
        ok = 0;
    }
    LOG("pthread_cond_timedwait monotonic timeout: rc=%d expected=%d%s\n",
        rc, ETIMEDOUT, ok ? "" : " FAILED");

    pthread_t worker;
    rc = pthread_create(&worker, NULL, sync_worker, &probe);
    if (rc != 0) {
        LOG("pthread_create failed rc=%d (%s)\n", rc, strerror(rc));
        ok = 0;
    } else {
        rc = pthread_mutex_lock(&probe.mutex);
        if (rc == 0) {
            while (!probe.ready && rc == 0) {
                struct timespec deadline;
                if (clock_gettime(CLOCK_MONOTONIC, &deadline) != 0) {
                    rc = errno;
                    break;
                }
                deadline.tv_sec += 2;
                rc = pthread_cond_timedwait(&probe.cond, &probe.mutex, &deadline);
            }
            if (rc != 0 || !probe.ready) ok = 0;
            pthread_mutex_unlock(&probe.mutex);
        } else {
            ok = 0;
        }
        int join_rc = pthread_join(worker, NULL);
        if (join_rc != 0 || probe.worker_status != 0) ok = 0;
        LOG("pthread_create/join + condition signal: wait_rc=%d join_rc=%d worker_rc=%d%s\n",
            rc, join_rc, probe.worker_status, ok ? "" : " FAILED");
    }

    pthread_cond_destroy(&probe.cond);
    pthread_mutex_destroy(&probe.mutex);
    return ok;
}

static int run_abi_probes(void) {
    int failures = 0;
    if (!test_monotonic_clock()) ++failures;
    if (!test_pthread_condition()) ++failures;
    if (!test_timed_rwlock()) ++failures;
    if (!test_memory_protection()) ++failures;
    if (!test_dynamic_loader()) ++failures;
    LOG("QNX ABI probe summary: %s (%d failed checks)\n",
        failures == 0 ? "PASS" : "FAIL", failures);
    return failures == 0;
}

int main(int argc, char **argv) {
    (void)argv;
    setbuf(stdout, NULL);
    const char *home = getenv("HOME");
    if (home != NULL) {
        char path[512];
        snprintf(path, sizeof(path), "%s/android-runtime-host.log", home);
        log_file = fopen(path, "w");
    }

    LOG("Passport Android Runtime host probe started pid=%ld argc=%d\n",
        (long)getpid(), argc);
    int abi_ok = run_abi_probes();

    screen_context_t context = 0;
    if (screen_create_context(&context, SCREEN_APPLICATION_CONTEXT) != 0) {
        LOG("screen_create_context failed errno=%d (%s)\n", errno, strerror(errno));
        return 1;
    }

    screen_window_t window = 0;
    if (screen_create_window(&window, context) != 0) {
        LOG("screen_create_window failed errno=%d (%s)\n", errno, strerror(errno));
        screen_destroy_context(context);
        return 2;
    }

    int group_rc = screen_create_window_group(window, "android-runtime-host-probe");
    LOG("screen_create_window_group rc=%d errno=%d (%s)\n",
        group_rc, errno, group_rc == 0 ? "ok" : strerror(errno));
    screen_set_window_property_cv(window, SCREEN_PROPERTY_ID_STRING,
                                  strlen("runtime-host-probe") + 1,
                                  "runtime-host-probe");

    int format = SCREEN_FORMAT_RGBA8888;
    int usage = SCREEN_USAGE_WRITE | SCREEN_USAGE_NATIVE;
    int alpha = 255;
    int position[2] = {0, 0};
    screen_set_window_property_iv(window, SCREEN_PROPERTY_FORMAT, &format);
    screen_set_window_property_iv(window, SCREEN_PROPERTY_USAGE, &usage);
    screen_set_window_property_iv(window, SCREEN_PROPERTY_GLOBAL_ALPHA, &alpha);
    screen_set_window_property_iv(window, SCREEN_PROPERTY_POSITION, position);

    int display_count = 0;
    screen_get_context_property_iv(context, SCREEN_PROPERTY_DISPLAY_COUNT, &display_count);
    if (display_count <= 0) {
        LOG("no Screen displays found\n");
        screen_destroy_window(window);
        screen_destroy_context(context);
        return 3;
    }
    screen_display_t *displays = calloc((size_t)display_count, sizeof(*displays));
    if (displays == NULL || screen_get_context_property_pv(
            context, SCREEN_PROPERTY_DISPLAYS, (void **)displays) != 0) {
        LOG("could not enumerate Screen displays errno=%d (%s)\n", errno, strerror(errno));
        free(displays);
        screen_destroy_window(window);
        screen_destroy_context(context);
        return 4;
    }

    int dimensions[2] = {0, 0};
    screen_get_display_property_iv(displays[0], SCREEN_PROPERTY_SIZE, dimensions);
    screen_set_window_property_pv(window, SCREEN_PROPERTY_DISPLAY,
                                  (void **)&displays[0]);
    free(displays);
    if (dimensions[0] <= 0 || dimensions[1] <= 0) {
        LOG("invalid display size %dx%d\n", dimensions[0], dimensions[1]);
        screen_destroy_window(window);
        screen_destroy_context(context);
        return 5;
    }
    screen_set_window_property_iv(window, SCREEN_PROPERTY_SIZE, dimensions);
    int visible = 1;
    screen_set_window_property_iv(window, SCREEN_PROPERTY_VISIBLE, &visible);
    LOG("display size %dx%d; allocating Screen buffer\n", dimensions[0], dimensions[1]);

    if (screen_create_window_buffers(window, 1) != 0) {
        LOG("screen_create_window_buffers failed errno=%d (%s)\n", errno, strerror(errno));
        screen_destroy_window(window);
        screen_destroy_context(context);
        return 6;
    }

    screen_buffer_t buffer = 0;
    void *pixels = NULL;
    int stride = 0;
    int buffer_size[2] = {0, 0};
    screen_get_window_property_pv(window, SCREEN_PROPERTY_RENDER_BUFFERS,
                                  (void **)&buffer);
    screen_get_buffer_property_pv(buffer, SCREEN_PROPERTY_POINTER, &pixels);
    screen_get_buffer_property_iv(buffer, SCREEN_PROPERTY_STRIDE, &stride);
    screen_get_buffer_property_iv(buffer, SCREEN_PROPERTY_BUFFER_SIZE, buffer_size);
    if (pixels == NULL || stride <= 0 || buffer_size[0] <= 0 || buffer_size[1] <= 0) {
        LOG("invalid Screen buffer ptr=%p stride=%d size=%dx%d\n",
            pixels, stride, buffer_size[0], buffer_size[1]);
        screen_destroy_window(window);
        screen_destroy_context(context);
        return 7;
    }

    draw_probe((unsigned char *)pixels, stride, buffer_size[0], buffer_size[1], abi_ok);
    int rect[4] = {0, 0, buffer_size[0], buffer_size[1]};
    int post_rc = screen_post_window(window, buffer, 1, rect, 0);
    int flush_rc = screen_flush_context(context, 0);
    LOG("screen post rc=%d flush rc=%d errno=%d; displaying %s for 30 seconds\n",
        post_rc, flush_rc, errno, abi_ok ? "A7 ABI" : "A7 ERR");
    if (post_rc != 0) {
        screen_destroy_window(window);
        screen_destroy_context(context);
        return 8;
    }

    sleep(30);
    screen_destroy_window(window);
    screen_destroy_context(context);
    if (log_file != NULL) fclose(log_file);
    return abi_ok ? 0 : 9;
}
