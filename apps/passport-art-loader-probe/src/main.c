#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <screen/screen.h>
#include <stdio.h>
#include <sys/stat.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define LIB_NAME "libart7-runtime-probe.so"
#define LOG_PATH "/accounts/1000/shared/documents/Passport ART Loader Probe.log"

static FILE *log_file;
static int log_ok;
static void log_line(const char *s) {
    fputs(s, stdout);
    fflush(stdout);
    if (log_file != NULL) {
        fputs(s, log_file);
        fflush(log_file);
        if (ferror(log_file)) log_ok = 0;
    }
}

static int load_art(const char *argv0) {
    char path[PATH_MAX];
    char logbuf[1024];
    snprintf(path, sizeof(path), "%s", LOG_PATH);
    log_file = fopen(path, "w");
    log_ok = log_file != NULL;
    if (log_file != NULL) {
        snprintf(logbuf, sizeof(logbuf), "Log file: %s\n", path);
        fputs(logbuf, stdout);
        fflush(stdout);
    } else {
        snprintf(logbuf, sizeof(logbuf), "FAIL: cannot open shared log %s: errno=%d (%s)\n",
                 path, errno, strerror(errno));
        fputs(logbuf, stdout);
        fflush(stdout);
    }

    snprintf(logbuf, sizeof(logbuf), "Passport ART7 loader probe started pid=%ld\n", (long)getpid());
    log_line(logbuf);
    snprintf(logbuf, sizeof(logbuf), "argv[0]=%s\n", argv0 != NULL ? argv0 : "(null)");
    log_line(logbuf);

    if (argv0 == NULL || argv0[0] == '\0') {
        log_line("FAIL: missing argv[0]; cannot identify installed app directory\n");
        return 0;
    }
    snprintf(logbuf, sizeof(logbuf), "LD_LIBRARY_PATH=%s\n",
             getenv("LD_LIBRARY_PATH") != NULL ? getenv("LD_LIBRARY_PATH") : "(unset)");
    log_line(logbuf);
    if (getcwd(path, sizeof(path)) != NULL) {
        snprintf(logbuf, sizeof(logbuf), "current working directory=%s\n", path);
        log_line(logbuf);
    } else {
        snprintf(logbuf, sizeof(logbuf), "getcwd failed errno=%d (%s)\n", errno, strerror(errno));
        log_line(logbuf);
    }
    const char *runtime_names[] = { "libstdc++.so.6", "libgcc_s.so.1" };
    for (size_t i = 0; i < sizeof(runtime_names) / sizeof(runtime_names[0]); ++i) {
        snprintf(path, sizeof(path), "lib/%s", runtime_names[i]);
        struct stat runtime_stat;
        if (stat(path, &runtime_stat) == 0) {
            snprintf(logbuf, sizeof(logbuf), "bundled dependency found: %s size=%lld\n",
                     path, (long long)runtime_stat.st_size);
        } else {
            snprintf(logbuf, sizeof(logbuf), "bundled dependency missing: %s errno=%d (%s)\n",
                     path, errno, strerror(errno));
        }
        log_line(logbuf);
    }

    /* BB10 maps packaged assets into app/native. In appdata, the installed
       directory is commonly /accounts/1000/appdata/<app-id>/app/native;
       try both paths and report file metadata before calling the loader. */
    const char *candidates[3] = {
        "lib/" LIB_NAME,
        "/accounts/1000/appdata/%s/app/native/lib/" LIB_NAME,
        LIB_NAME
    };
    void *handle = NULL;
    for (int i = 0; i < 3 && handle == NULL; ++i) {
        if (i == 1) {
            if (argv0 == NULL || strchr(argv0, '/') != NULL || strstr(argv0, "..") != NULL ||
                snprintf(path, sizeof(path), candidates[i], argv0) >= (int)sizeof(path)) {
                log_line("SKIP: cannot form safe appdata path from argv[0]\n");
                continue;
            }
        } else {
            snprintf(path, sizeof(path), "%s", candidates[i]);
        }
        struct stat st;
        if (stat(path, &st) == 0) {
            snprintf(logbuf, sizeof(logbuf), "candidate exists: %s size=%lld mode=%o\n",
                     path, (long long)st.st_size, (unsigned int)(st.st_mode & 07777));
        } else {
            snprintf(logbuf, sizeof(logbuf), "candidate missing/unreadable: %s errno=%d (%s)\n",
                     path, errno, strerror(errno));
        }
        log_line(logbuf);
        snprintf(logbuf, sizeof(logbuf), "trying dlopen: %s\n", path);
        log_line(logbuf);
        dlerror();
        handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
        if (handle == NULL) {
            const char *error = dlerror();
            snprintf(logbuf, sizeof(logbuf), "load failed: %s\n", error != NULL ? error : "unknown loader error");
            log_line(logbuf);
        }
    }
    if (handle == NULL) {
        log_line("FAIL: ART library not loaded from any packaged path\n");
        return 0;
    }
    log_line("PASS: dlopen succeeded\n");

    dlerror();
    void *symbol = dlsym(handle, "JNI_CreateJavaVM");
    const char *error = dlerror();
    if (symbol == NULL || error != NULL) {
        snprintf(logbuf, sizeof(logbuf), "FAIL: JNI_CreateJavaVM not found: %s\n", error != NULL ? error : "symbol missing");
        log_line(logbuf);
        dlclose(handle);
        return 0;
    }
    snprintf(logbuf, sizeof(logbuf), "PASS: JNI_CreateJavaVM symbol=%p (not called)\n", symbol);
    log_line(logbuf);
    log_line("LIMIT: ART initialization, boot image, DEX, and APK execution were not tested\n");
    dlclose(handle);
    log_line("SUMMARY: ART library load probe PASS\n");
    if (log_file != NULL && fsync(fileno(log_file)) != 0) {
        log_ok = 0;
        snprintf(logbuf, sizeof(logbuf), "FAIL: fsync shared log: errno=%d (%s)\n", errno, strerror(errno));
        fputs(logbuf, stdout);
        fflush(stdout);
    }
    return 1;
}

static void fill(unsigned char *pixels, int stride, int width, int height, int state) {
    /* Green: ART library/symbol pass and shared log writable.
       Amber: ART passed but the shared log could not be written.
       Red: ART library load or JNI symbol check failed. */
    unsigned char r = state == 1 ? 12 : (state == 2 ? 180 : 132);
    unsigned char g = state == 1 ? 105 : (state == 2 ? 110 : 30);
    unsigned char b = state == 1 ? 82 : (state == 2 ? 10 : 30);
    for (int y = 0; y < height; ++y) {
        for (int x = 0; x < width; ++x) {
            unsigned char *p = pixels + y * stride + x * 4;
            p[0] = r; p[1] = g; p[2] = b; p[3] = 255;
        }
    }
}

int main(int argc, char **argv) {
    (void)argc;
    int ok = load_art(argv != NULL ? argv[0] : NULL);
    int screen_state = ok ? (log_ok ? 1 : 2) : 0;
    screen_context_t context = 0;
    screen_window_t window = 0;
    screen_buffer_t buffer = 0;
    screen_display_t display = 0;
    screen_display_t *displays = NULL;
    void *pixels = NULL;
    int dimensions[2] = {0, 0}, stride = 0, buffer_size[2] = {0, 0};
    int format = SCREEN_FORMAT_RGBA8888, usage = SCREEN_USAGE_WRITE | SCREEN_USAGE_NATIVE;
    int rc = screen_create_context(&context, SCREEN_APPLICATION_CONTEXT);
    if (rc != 0) { log_line("FAIL: screen_create_context\n"); return 2; }
    if (screen_create_window(&window, context) != 0) { log_line("FAIL: screen_create_window\n"); screen_destroy_context(context); return 3; }
    screen_create_window_group(window, "art-loader-probe");
    screen_set_window_property_cv(window, SCREEN_PROPERTY_ID_STRING,
                                  (int)strlen("art-loader-probe") + 1,
                                  "art-loader-probe");
    screen_set_window_property_iv(window, SCREEN_PROPERTY_FORMAT, &format);
    screen_set_window_property_iv(window, SCREEN_PROPERTY_USAGE, &usage);
    int count = 0;
    screen_get_context_property_iv(context, SCREEN_PROPERTY_DISPLAY_COUNT, &count);
    if (count <= 0) {
        log_line("FAIL: no Screen display\n"); screen_destroy_window(window); screen_destroy_context(context); return 4;
    }
    displays = calloc((size_t)count, sizeof(*displays));
    if (displays == NULL || screen_get_context_property_pv(context, SCREEN_PROPERTY_DISPLAYS, (void **)displays) != 0) {
        log_line("FAIL: Screen display enumeration\n"); free(displays); screen_destroy_window(window); screen_destroy_context(context); return 4;
    }
    display = displays[0];
    free(displays);
    screen_get_display_property_iv(display, SCREEN_PROPERTY_SIZE, dimensions);
    screen_set_window_property_pv(window, SCREEN_PROPERTY_DISPLAY, (void **)&display);
    screen_set_window_property_iv(window, SCREEN_PROPERTY_SIZE, dimensions);
    int visible = 1;
    screen_set_window_property_iv(window, SCREEN_PROPERTY_VISIBLE, &visible);
    if (screen_create_window_buffers(window, 1) != 0) {
        log_line("FAIL: screen_create_window_buffers\n"); screen_destroy_window(window); screen_destroy_context(context); return 5;
    }
    screen_get_window_property_pv(window, SCREEN_PROPERTY_RENDER_BUFFERS, (void **)&buffer);
    screen_get_buffer_property_pv(buffer, SCREEN_PROPERTY_POINTER, &pixels);
    screen_get_buffer_property_iv(buffer, SCREEN_PROPERTY_STRIDE, &stride);
    screen_get_buffer_property_iv(buffer, SCREEN_PROPERTY_BUFFER_SIZE, buffer_size);
    if (pixels == NULL || stride <= 0) {
        log_line("FAIL: invalid Screen buffer\n"); screen_destroy_window(window); screen_destroy_context(context); return 6;
    }
    fill((unsigned char *)pixels, stride, buffer_size[0], buffer_size[1], screen_state);
    int rect[4] = {0, 0, buffer_size[0], buffer_size[1]};
    rc = screen_post_window(window, buffer, 1, rect, 0);
    screen_flush_context(context, 0);
    if (rc == 0) {
        if (screen_state == 1) log_line("RESULT: GREEN — ART shared library loaded, JNI symbol found, shared log writable\n");
        else if (screen_state == 2) log_line("RESULT: AMBER — ART loaded, but shared log is not writable\n");
        else log_line("RESULT: RED — ART shared library load or JNI symbol check failed\n");
    } else {
        log_line("FAIL: screen_post_window\n");
    }
    sleep(30);
    screen_destroy_window(window);
    screen_destroy_context(context);
    if (log_file != NULL) {
        fflush(log_file);
        fsync(fileno(log_file));
        fclose(log_file);
    }
    return (ok && rc == 0) ? 0 : 7;
}
