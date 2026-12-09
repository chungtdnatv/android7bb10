#include <dlfcn.h>
#include <errno.h>
#include <limits.h>
#include <screen/screen.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define ART_LIBRARY "libart7-runtime-probe.so"
#define LOG_PATH "/accounts/1000/shared/documents/Passport ART VM Probe.log"
#define DATA_PATH "/accounts/1000/shared/documents/Passport ART VM Probe data"
#define JNI_VERSION_1_6 0x00010006
#define JNI_OK 0

typedef int32_t jint;
typedef uint8_t jboolean;
typedef struct JavaVMOption {
    const char *optionString;
    void *extraInfo;
} JavaVMOption;
typedef struct JavaVMInitArgs {
    jint version;
    jint nOptions;
    JavaVMOption *options;
    jboolean ignoreUnrecognized;
} JavaVMInitArgs;
typedef jint (*jni_create_vm_fn)(void **vm, void **env, void *args);
typedef jint (*jni_get_created_vms_fn)(void **vms, jint capacity, jint *count);

static FILE *log_file;
static int log_ok;

static void log_line(const char *message) {
    fputs(message, stdout);
    fflush(stdout);
    if (log_file != NULL) {
        fputs(message, log_file);
        fflush(log_file);
        if (ferror(log_file)) log_ok = 0;
    }
}

static int path_exists(const char *path, const char *label) {
    struct stat st;
    char line[PATH_MAX + 256];
    if (stat(path, &st) == 0 && S_ISREG(st.st_mode)) {
        snprintf(line, sizeof(line), "PASS: %s exists (%lld bytes): %s\n",
                 label, (long long)st.st_size, path);
        log_line(line);
        return 1;
    }
    snprintf(line, sizeof(line), "FAIL: %s unavailable: %s errno=%d (%s)\n",
             label, path, errno, strerror(errno));
    log_line(line);
    return 0;
}

static int directory_exists(const char *path, const char *label) {
    struct stat st;
    char line[PATH_MAX + 256];
    if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
        snprintf(line, sizeof(line), "PASS: %s directory: %s\n", label, path);
        log_line(line);
        return 1;
    }
    snprintf(line, sizeof(line), "FAIL: %s directory unavailable: %s errno=%d (%s)\n",
             label, path, errno, strerror(errno));
    log_line(line);
    return 0;
}

static int read_bootclasspath(const char *root, char *out, size_t out_size) {
    char list_path[PATH_MAX];
    char dex_path[PATH_MAX];
    char line[256];
    char logbuf[PATH_MAX + 256];
    if (snprintf(list_path, sizeof(list_path), "%s/app/native/boot/bootclasspath.txt", root) >= (int)sizeof(list_path)) {
        log_line("FAIL: bootclasspath list path too long\n");
        return 0;
    }
    FILE *list = fopen(list_path, "r");
    if (list == NULL) {
        snprintf(logbuf, sizeof(logbuf), "FAIL: cannot open bootclasspath list %s: errno=%d (%s)\n",
                 list_path, errno, strerror(errno));
        log_line(logbuf);
        return 0;
    }

    out[0] = '\0';
    size_t count = 0;
    while (fgets(line, sizeof(line), list) != NULL) {
        size_t n = strcspn(line, "\r\n");
        line[n] = '\0';
        if (n == 0 || line[0] == '#') continue;
        if (strchr(line, '/') != NULL || strchr(line, ':') != NULL || strstr(line, "..") != NULL) {
            snprintf(logbuf, sizeof(logbuf), "FAIL: unsafe bootclasspath entry: %s\n", line);
            log_line(logbuf);
            fclose(list);
            return 0;
        }
        if (snprintf(dex_path, sizeof(dex_path), "%s/app/native/boot/%s", root, line) >= (int)sizeof(dex_path) ||
            !path_exists(dex_path, "boot class DEX")) {
            fclose(list);
            return 0;
        }
        size_t used = strlen(out);
        int written = snprintf(out + used, out_size - used, "%s%s",
                               count == 0 ? "" : ":", dex_path);
        if (written < 0 || (size_t)written >= out_size - used) {
            log_line("FAIL: bootclasspath exceeds buffer\n");
            fclose(list);
            return 0;
        }
        ++count;
    }
    int read_error = ferror(list);
    fclose(list);
    if (read_error || count == 0) {
        log_line("FAIL: bootclasspath list is empty or unreadable\n");
        return 0;
    }
    snprintf(logbuf, sizeof(logbuf), "PASS: bootclasspath has %lu DEX files\n", (unsigned long)count);
    log_line(logbuf);
    return 1;
}

static int initialize_art(const char *app_root) {
    char art_path[PATH_MAX];
    char javacore_path[PATH_MAX];
    char openjdk_path[PATH_MAX];
    char image_path[PATH_MAX];
    char oat_path[PATH_MAX];
    char data_path[PATH_MAX];
    char bootclasspath[PATH_MAX * 4];
    char boot_option[PATH_MAX * 4 + 32];
    char image_option[PATH_MAX + 32];
    char no_image_option[PATH_MAX + 64];
    char logbuf[PATH_MAX + 256];
    void *handle = NULL;
    void *vm = NULL;
    void *env = NULL;
    jint vm_count = 0;

    if (snprintf(art_path, sizeof(art_path), "%s/app/native/lib/%s", app_root, ART_LIBRARY) >= (int)sizeof(art_path) ||
        snprintf(javacore_path, sizeof(javacore_path), "%s/app/native/lib/libjavacore.so", app_root) >= (int)sizeof(javacore_path) ||
        snprintf(openjdk_path, sizeof(openjdk_path), "%s/app/native/lib/libopenjdk.so", app_root) >= (int)sizeof(openjdk_path) ||
        snprintf(image_path, sizeof(image_path), "%s/app/native/boot/boot.art", app_root) >= (int)sizeof(image_path) ||
        snprintf(oat_path, sizeof(oat_path), "%s/app/native/boot/boot.oat", app_root) >= (int)sizeof(oat_path) ||
        snprintf(data_path, sizeof(data_path), "%s", DATA_PATH) >= (int)sizeof(data_path)) {
        log_line("FAIL: runtime path exceeds PATH_MAX\n");
        return 0;
    }
    if (mkdir(data_path, 0777) != 0 && errno != EEXIST) {
        snprintf(logbuf, sizeof(logbuf), "FAIL: mkdir(%s): errno=%d (%s)\n", data_path, errno, strerror(errno));
        log_line(logbuf);
        return 0;
    }
    if (!directory_exists(data_path, "ANDROID_DATA directory")) {
        return 0;
    }
    char data_test_path[PATH_MAX];
    if (snprintf(data_test_path, sizeof(data_test_path), "%s/.art-write-test", data_path) >= (int)sizeof(data_test_path)) {
        log_line("FAIL: ANDROID_DATA test path exceeds PATH_MAX\n");
        return 0;
    }
    FILE *data_test = fopen(data_test_path, "w");
    if (data_test == NULL) {
        snprintf(logbuf, sizeof(logbuf), "FAIL: ANDROID_DATA is not writable: errno=%d (%s)\n", errno, strerror(errno));
        log_line(logbuf);
        return 0;
    }
    fclose(data_test);
    unlink(data_test_path);
    log_line("PASS: ANDROID_DATA is writable\n");
    char android_root[PATH_MAX];
    char icu_data_path[PATH_MAX];
    if (snprintf(android_root, sizeof(android_root), "%s/app/native/system", app_root) >= (int)sizeof(android_root) ||
        snprintf(icu_data_path, sizeof(icu_data_path), "%s/usr/icu", android_root) >= (int)sizeof(icu_data_path)) {
        log_line("FAIL: ANDROID_ROOT or ICU_DATA path exceeds PATH_MAX\n");
        return 0;
    }
    setenv("ANDROID_DATA", data_path, 1);
    setenv("ANDROID_ROOT", android_root, 1);
    setenv("ICU_DATA", icu_data_path, 1);
    snprintf(logbuf, sizeof(logbuf), "ANDROID_DATA=%s\nANDROID_ROOT=%s\nICU_DATA=%s\n",
             data_path, android_root, icu_data_path);
    log_line(logbuf);

    int have_art = path_exists(art_path, "ART shared library");
    int have_javacore = path_exists(javacore_path, "Android 7 libjavacore JNI library");
    int have_openjdk = path_exists(openjdk_path, "Android 7 libopenjdk JNI library");
    int have_appdata = directory_exists("/accounts/1000/appdata", "appdata root");
    int have_bootclasspath = read_bootclasspath(app_root, bootclasspath, sizeof(bootclasspath));
    if (!have_art || !have_javacore || !have_openjdk || !have_appdata || !have_bootclasspath) {
        log_line("BLOCKED: ART init not called; required runtime artifacts are incomplete\n");
        return 0;
    }
    struct stat image_stat;
    int image_mode = stat(image_path, &image_stat) == 0 && S_ISREG(image_stat.st_mode);
    if (image_mode) {
        path_exists(image_path, "ART boot image");
    } else {
        log_line("INFO: no boot image staged; using ART's no-image initialization path\n");
    }
    if (image_mode && !path_exists(oat_path, "ART boot OAT")) {
        log_line("BLOCKED: boot.art exists but matching boot.oat is missing\n");
        return 0;
    }
    log_line(image_mode
        ? "BOOT MODE: image + matching OAT\n"
        : "BOOT MODE: no-image; ART will initialize from the supplied boot class path\n");

    snprintf(logbuf, sizeof(logbuf), "dlopen ART: %s\n", art_path);
    log_line(logbuf);
    dlerror();
    handle = dlopen(art_path, RTLD_NOW | RTLD_LOCAL);
    if (handle == NULL) {
        const char *error = dlerror();
        snprintf(logbuf, sizeof(logbuf), "FAIL: dlopen ART: %s\n", error != NULL ? error : "unknown loader error");
        log_line(logbuf);
        return 0;
    }
    dlerror();
    jni_create_vm_fn create_vm = (jni_create_vm_fn)dlsym(handle, "JNI_CreateJavaVM");
    const char *error = dlerror();
    if (create_vm == NULL || error != NULL) {
        snprintf(logbuf, sizeof(logbuf), "FAIL: dlsym JNI_CreateJavaVM: %s\n", error != NULL ? error : "symbol missing");
        log_line(logbuf);
        dlclose(handle);
        return 0;
    }
    jni_get_created_vms_fn get_vms = (jni_get_created_vms_fn)dlsym(handle, "JNI_GetCreatedJavaVMs");
    if (snprintf(boot_option, sizeof(boot_option), "-Xbootclasspath:%s", bootclasspath) >= (int)sizeof(boot_option) ||
        snprintf(image_option, sizeof(image_option), "-Ximage:%s", image_path) >= (int)sizeof(image_option) ||
        snprintf(no_image_option, sizeof(no_image_option),
                 "-Ximage:%s/app/native/system/non-existent/core.art", app_root) >= (int)sizeof(no_image_option)) {
        log_line("FAIL: ART VM option exceeds buffer\n");
        dlclose(handle);
        return 0;
    }

    JavaVMOption options[] = {
        { boot_option, NULL },
        { image_mode ? image_option : no_image_option, NULL },
        { "-Xnoimage-dex2oat", NULL },
        { "-Xnodex2oat", NULL },
        { "-Xms32m", NULL },
        { "-Xmx128m", NULL },
        { "-Xcheck:jni", NULL }
    };
    jint option_count = (jint)(sizeof(options) / sizeof(options[0]));
    JavaVMInitArgs args = { JNI_VERSION_1_6, option_count, options, 0 };
    log_line(image_mode
        ? "CALL: JNI_CreateJavaVM(JNI_VERSION_1_6, bootclasspath + boot.art, -Xcheck:jni)\n"
        : "CALL: JNI_CreateJavaVM(JNI_VERSION_1_6, bootclasspath, missing -Ximage, -Xnoimage-dex2oat, -Xnodex2oat, -Xcheck:jni)\n");
    if (log_file != NULL) fsync(fileno(log_file));
    jint rc = create_vm(&vm, &env, &args);
    snprintf(logbuf, sizeof(logbuf), "JNI_CreateJavaVM returned %d; vm=%p env=%p\n", rc, vm, env);
    log_line(logbuf);
    if (rc != JNI_OK || vm == NULL || env == NULL) {
        log_line("FAIL: ART VM initialization did not complete\n");
        dlclose(handle);
        return 0;
    }
    if (get_vms != NULL) {
        void *vms[2] = { NULL, NULL };
        jint count_rc = get_vms(vms, 2, &vm_count);
        snprintf(logbuf, sizeof(logbuf), "JNI_GetCreatedJavaVMs rc=%d count=%d first=%p\n",
                 count_rc, vm_count, vms[0]);
        log_line(logbuf);
    } else {
        log_line("WARN: JNI_GetCreatedJavaVMs symbol unavailable\n");
    }
    log_line("PASS: ART VM initialized. No application DEX or APK was executed.\n");
    if (log_file != NULL) fsync(fileno(log_file));
    /* Keep both VM and its backing library alive until the UI exits.
       The OS reclaims them when this short-lived process exits. */
    return 1;
}

typedef struct {
    unsigned char r, g, b, a;
} UiColor;

typedef struct {
    unsigned char *pixels;
    int stride, width, height;
    float scale;
    int offset_x, offset_y;
} UiCanvas;

static int ui_vm_state = 1; /* 1=starting, 2=ready, 3=not ready */

static const unsigned char *glyph_rows(char ch) {
    static const unsigned char alphanumeric[36][7] = {
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30}, {14,17,16,16,16,17,14},
        {30,17,17,17,17,17,30}, {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17}, {14,4,4,4,4,4,14},
        {7,2,2,2,18,18,12}, {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17}, {14,17,17,17,17,17,14},
        {30,17,17,30,16,16,16}, {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4}, {17,17,17,17,17,17,14},
        {17,17,17,17,17,10,4}, {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {14,16,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,1,14}
    };
    static const unsigned char dash[7] = {0,0,0,31,0,0,0};
    static const unsigned char slash[7] = {1,2,2,4,8,8,16};
    static const unsigned char period[7] = {0,0,0,0,0,4,4};
    static const unsigned char colon[7] = {0,4,4,0,4,4,0};
    static const unsigned char plus[7] = {0,4,4,31,4,4,0};
    static const unsigned char question[7] = {14,17,1,2,4,0,4};
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 'a' + 'A');
    if (ch >= 'A' && ch <= 'Z') return alphanumeric[ch - 'A'];
    if (ch >= '0' && ch <= '9') return alphanumeric[26 + ch - '0'];
    switch (ch) {
        case '-': return dash;
        case '/': return slash;
        case '.': return period;
        case ':': return colon;
        case '+': return plus;
        default: return question;
    }
}

static void ui_rect(UiCanvas *c, int x, int y, int w, int h, UiColor color) {
    int x0 = c->offset_x + (int)(x * c->scale);
    int y0 = c->offset_y + (int)(y * c->scale);
    int x1 = c->offset_x + (int)((x + w) * c->scale);
    int y1 = c->offset_y + (int)((y + h) * c->scale);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->width) x1 = c->width;
    if (y1 > c->height) y1 = c->height;
    for (int py = y0; py < y1; ++py) {
        unsigned char *row = c->pixels + py * c->stride;
        for (int px = x0; px < x1; ++px) {
            unsigned char *p = row + px * 4;
            p[0] = color.r; p[1] = color.g; p[2] = color.b; p[3] = color.a;
        }
    }
}

static void ui_round_rect(UiCanvas *c, int x, int y, int w, int h, int radius, UiColor color) {
    int x0 = c->offset_x + (int)(x * c->scale);
    int y0 = c->offset_y + (int)(y * c->scale);
    int x1 = c->offset_x + (int)((x + w) * c->scale);
    int y1 = c->offset_y + (int)((y + h) * c->scale);
    int r = (int)(radius * c->scale);
    int rr = r * r;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > c->width) x1 = c->width;
    if (y1 > c->height) y1 = c->height;
    for (int py = y0; py < y1; ++py) {
        for (int px = x0; px < x1; ++px) {
            int cx = px < x0 + r ? x0 + r : (px >= x1 - r ? x1 - r - 1 : px);
            int cy = py < y0 + r ? y0 + r : (py >= y1 - r ? y1 - r - 1 : py);
            int dx = px - cx, dy = py - cy;
            if (dx * dx + dy * dy > rr) continue;
            unsigned char *p = c->pixels + py * c->stride + px * 4;
            p[0] = color.r; p[1] = color.g; p[2] = color.b; p[3] = color.a;
        }
    }
}

static void ui_text(UiCanvas *c, int x, int y, const char *text, int size, UiColor color) {
    for (const char *s = text; *s != '\0'; ++s, x += size * 6) {
        if (*s == ' ') continue;
        const unsigned char *rows = glyph_rows(*s);
        for (int row = 0; row < 7; ++row) {
            for (int col = 0; col < 5; ++col) {
                if ((rows[row] & (1u << (4 - col))) != 0) {
                    ui_rect(c, x + col * size, y + row * size, size, size, color);
                }
            }
        }
    }
}

static void ui_pill(UiCanvas *c, int x, int y, int w, const char *label,
                    UiColor fill, UiColor text) {
    ui_round_rect(c, x, y, w, 34, 16, fill);
    ui_text(c, x + 12, y + 11, label, 2, text);
}

static void fill_screen(unsigned char *pixels, int stride, int width, int height) {
    const UiColor bg = {8, 13, 22, 255}, panel = {17, 26, 40, 255};
    const UiColor panel2 = {21, 32, 48, 255}, white = {235, 242, 250, 255};
    const UiColor muted = {135, 151, 171, 255}, teal = {61, 220, 183, 255};
    const UiColor blue = {116, 157, 255, 255}, amber = {255, 197, 91, 255};
    const UiColor green = {86, 224, 164, 255}, red = {255, 111, 116, 255};
    UiCanvas c = {pixels, stride, width, height, (float)(width < height ? width : height) / 720.0f, 0, 0};
    c.offset_x = (width - (int)(720 * c.scale)) / 2;
    c.offset_y = (height - (int)(720 * c.scale)) / 2;
    ui_rect(&c, 0, 0, 720, 720, bg);

    /* Header */
    ui_round_rect(&c, 34, 30, 48, 48, 14, teal);
    ui_text(&c, 48, 42, "A", 3, bg);
    ui_text(&c, 96, 34, "PASSPORT", 3, white);
    ui_text(&c, 98, 57, "ANDROID RUNTIME", 1, muted);
    ui_pill(&c, 530, 37, 156, "POC BUILD", panel2, teal);

    /* Main runtime card */
    ui_round_rect(&c, 32, 104, 656, 220, 24, panel);
    ui_rect(&c, 56, 128, 4, 24, teal);
    ui_text(&c, 72, 132, "ANDROID 7.1.2 / ARM", 2, muted);
    ui_text(&c, 56, 168, "ART ON QNX", 4, white);
    ui_text(&c, 58, 215, "BLACKBERRY PASSPORT", 2, muted);
    if (ui_vm_state == 2) {
        ui_pill(&c, 56, 260, 154, "VM READY", (UiColor){20, 67, 57, 255}, green);
        ui_text(&c, 224, 271, "JNI VM INITIALIZED", 2, green);
    } else if (ui_vm_state == 3) {
        ui_pill(&c, 56, 260, 168, "CHECK FAILED", (UiColor){72, 38, 43, 255}, red);
        ui_text(&c, 238, 271, "SEE SHARED LOG", 2, red);
    } else {
        ui_pill(&c, 56, 260, 176, "VM STARTING", (UiColor){67, 53, 34, 255}, amber);
        ui_text(&c, 246, 271, "INITIALIZATION PROBE", 2, amber);
    }
    ui_text(&c, 56, 302, "NATIVE SCREEN / ANDROID ART", 1, muted);

    /* Evidence cards */
    ui_round_rect(&c, 32, 344, 320, 174, 20, panel);
    ui_round_rect(&c, 368, 344, 320, 174, 20, panel);
    ui_text(&c, 52, 364, "RUNTIME INPUTS", 2, blue);
    ui_text(&c, 52, 402, "ART + JNI LIBRARIES", 2, white);
    ui_text(&c, 52, 438, "ANDROID 7 BOOT DEX", 2, white);
    ui_text(&c, 52, 474, "NO-IMAGE VM MODE", 2, white);
    ui_text(&c, 388, 364, "POC SCOPE", 2, teal);
    ui_text(&c, 388, 402, "QNX NATIVE UI", 2, white);
    ui_text(&c, 388, 438, "JNI VM INITIALIZATION", 2, white);
    ui_text(&c, 388, 474, "NO APK EXECUTED", 2, white);

    /* Device and scope footer */
    ui_rect(&c, 32, 548, 656, 1, panel2);
    ui_text(&c, 36, 568, "TARGET", 1, muted);
    ui_pill(&c, 36, 590, 102, "ARMV7", panel2, blue);
    ui_pill(&c, 150, 590, 82, "QNX", panel2, blue);
    ui_pill(&c, 244, 590, 154, "MSM8974", panel2, blue);
    ui_text(&c, 36, 650, "PROOF OF CONCEPT - NOT AN ANDROID APP", 1, muted);
}

int main(int argc, char **argv) {
    (void)argc;
    char cwd[PATH_MAX];
    char line[PATH_MAX + 256];
    log_file = fopen(LOG_PATH, "w");
    log_ok = log_file != NULL;
    if (log_file == NULL) {
        snprintf(line, sizeof(line), "FAIL: cannot open shared log %s: errno=%d (%s)\n", LOG_PATH, errno, strerror(errno));
        fputs(line, stdout); fflush(stdout);
    }
    log_line("Passport ART VM initialization probe started\n");
    snprintf(line, sizeof(line), "argv[0]=%s\n", argv != NULL && argv[0] != NULL ? argv[0] : "(null)");
    log_line(line);
    if (getcwd(cwd, sizeof(cwd)) == NULL) {
        snprintf(line, sizeof(line), "FAIL: getcwd: errno=%d (%s)\n", errno, strerror(errno));
        log_line(line);
        return 1;
    }
    snprintf(line, sizeof(line), "appdata working directory=%s\n", cwd);
    log_line(line);
    screen_context_t context = 0;
    screen_window_t window = 0;
    screen_buffer_t buffer = 0;
    screen_display_t *displays = NULL;
    screen_display_t display = 0;
    void *pixels = NULL;
    int count = 0, stride = 0, dimensions[2] = {0, 0}, size[2] = {0, 0};
    int format = SCREEN_FORMAT_RGBA8888, usage = SCREEN_USAGE_WRITE | SCREEN_USAGE_NATIVE;
    if (screen_create_context(&context, SCREEN_APPLICATION_CONTEXT) != 0 || screen_create_window(&window, context) != 0) {
        log_line("FAIL: Screen context/window creation\n");
        return 2;
    }
    screen_create_window_group(window, "art-vm-probe");
    screen_set_window_property_cv(window, SCREEN_PROPERTY_ID_STRING, (int)strlen("art-vm-probe") + 1, "art-vm-probe");
    screen_set_window_property_iv(window, SCREEN_PROPERTY_FORMAT, &format);
    screen_set_window_property_iv(window, SCREEN_PROPERTY_USAGE, &usage);
    screen_get_context_property_iv(context, SCREEN_PROPERTY_DISPLAY_COUNT, &count);
    if (count <= 0 || (displays = calloc((size_t)count, sizeof(*displays))) == NULL ||
        screen_get_context_property_pv(context, SCREEN_PROPERTY_DISPLAYS, (void **)displays) != 0) {
        log_line("FAIL: Screen display enumeration\n");
        free(displays); screen_destroy_window(window); screen_destroy_context(context);
        return 3;
    }
    display = displays[0]; free(displays);
    screen_get_display_property_iv(display, SCREEN_PROPERTY_SIZE, dimensions);
    screen_set_window_property_pv(window, SCREEN_PROPERTY_DISPLAY, (void **)&display);
    screen_set_window_property_iv(window, SCREEN_PROPERTY_SIZE, dimensions);
    int visible = 1;
    screen_set_window_property_iv(window, SCREEN_PROPERTY_VISIBLE, &visible);
    if (screen_create_window_buffers(window, 1) != 0) {
        log_line("FAIL: Screen buffer creation\n");
        screen_destroy_window(window); screen_destroy_context(context);
        return 4;
    }
    screen_get_window_property_pv(window, SCREEN_PROPERTY_RENDER_BUFFERS, (void **)&buffer);
    screen_get_buffer_property_pv(buffer, SCREEN_PROPERTY_POINTER, &pixels);
    screen_get_buffer_property_iv(buffer, SCREEN_PROPERTY_STRIDE, &stride);
    screen_get_buffer_property_iv(buffer, SCREEN_PROPERTY_BUFFER_SIZE, size);
    if (pixels == NULL || stride <= 0) {
        log_line("FAIL: invalid Screen buffer\n");
        screen_destroy_window(window); screen_destroy_context(context);
        return 5;
    }
    fill_screen((unsigned char *)pixels, stride, size[0], size[1]);
    int rect[4] = {0, 0, size[0], size[1]};
    int post_rc = screen_post_window(window, buffer, 1, rect, 0);
    screen_flush_context(context, 0);
    log_line(post_rc == 0 ? "Screen: green=probe UI running; see ART RESULT in log (30 seconds)\n"
                          : "FAIL: screen_post_window\n");
    if (post_rc == 0) {
        log_line("ART ATTEMPT: starting runtime checks after PoC UI is visible\n");
        int art_ok = initialize_art(cwd);
        ui_vm_state = art_ok ? 2 : 3;
        fill_screen((unsigned char *)pixels, stride, size[0], size[1]);
        if (screen_post_window(window, buffer, 1, rect, 0) == 0) screen_flush_context(context, 0);
        log_line(art_ok ? "ART RESULT: JNI_CreateJavaVM returned JNI_OK with non-null VM/JNI pointers; no app DEX/APK executed\n"
                        : "ART RESULT: no successful VM initialization; see preceding PASS/FAIL/BLOCKED lines\n");
    }
    sleep(30);
    screen_destroy_window(window);
    screen_destroy_context(context);
    if (log_file != NULL) {
        fflush(log_file); fsync(fileno(log_file)); fclose(log_file);
    }
    return post_rc == 0 ? 0 : 6;
}
