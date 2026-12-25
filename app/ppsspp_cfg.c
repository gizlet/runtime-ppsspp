#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif

#include "ppsspp_cfg.h"

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static void copy_str(char *dst, size_t dst_sz, const char *src) {
    if (!dst || dst_sz == 0) {
        return;
    }
    if (!src) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if (n >= dst_sz) {
        n = dst_sz - 1;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}

static int ci_starts_with(const char *s, const char *prefix) {
    while (*prefix) {
        if (tolower((unsigned char)*s) != tolower((unsigned char)*prefix)) {
            return 0;
        }
        s++;
        prefix++;
    }
    return 1;
}

static int ci_equals(const char *a, const char *b) {
    while (*a && *b) {
        if (tolower((unsigned char)*a) != tolower((unsigned char)*b)) {
            return 0;
        }
        a++;
        b++;
    }
    return *a == '\0' && *b == '\0';
}

const char *ppsspp_lang_from_env(const char *gizlet_lang) {
    if (!gizlet_lang || !gizlet_lang[0]) {
        return "en_US";
    }
    if (ci_starts_with(gizlet_lang, "zh_tw") ||
        ci_starts_with(gizlet_lang, "zh-tw") ||
        ci_starts_with(gizlet_lang, "zh_hk") ||
        ci_starts_with(gizlet_lang, "zh-hk") ||
        ci_starts_with(gizlet_lang, "zh_mo") ||
        ci_starts_with(gizlet_lang, "zh-mo") ||
        ci_starts_with(gizlet_lang, "zh-hant") ||
        ci_starts_with(gizlet_lang, "zh_hant")) {
        return "zh_TW";
    }
    if (ci_starts_with(gizlet_lang, "zh")) {
        return "zh_CN";
    }
    if (ci_starts_with(gizlet_lang, "ja")) {
        return "ja_JP";
    }
    if (ci_starts_with(gizlet_lang, "ko")) {
        return "ko_KR";
    }
    return "en_US";
}

struct kv_pair {
    const char *name;
    const char *code;
};

/*
 * SDL3 SDL_GamepadButton / SDL_GamepadAxis -> PPSSPP v2.0 DEVICE_ID_PAD_0 (10).
 * Verified against PPSSPP v2.0 SDL/SDLJoystick.cpp and Common/Input/KeyCodes.h:
 * - left_trigger  -> JOYSTICK_AXIS_LTRIGGER (17) => 4000 + 17*2 + 0 = 4034
 * - right_trigger -> JOYSTICK_AXIS_RTRIGGER (18) => 4000 + 18*2 + 0 = 4036
 */
static const struct kv_pair k_gamepad_table[] = {
    {"dpad_up", "10-19"},
    {"dpad_down", "10-20"},
    {"dpad_left", "10-21"},
    {"dpad_right", "10-22"},
    {"south", "10-189"},
    {"east", "10-190"},
    {"west", "10-191"},
    {"north", "10-188"},
    {"left_shoulder", "10-193"},
    {"right_shoulder", "10-192"},
    {"left_trigger", "10-4034"},
    {"right_trigger", "10-4036"},
    {"back", "10-196"},
    {"start", "10-197"},
    {"left_stick", "10-106"},
    {"right_stick", "10-107"},
};

/*
 * W3C KeyboardEvent.code -> PPSSPP v2.0 DEVICE_ID_KEYBOARD (1).
 * Verified against PPSSPP v2.0 SDL/NKCodeFromSDL.h and Common/Input/KeyCodes.h.
 */
static const struct kv_pair k_keyboard_table[] = {
    {"KeyA", "1-29"}, {"KeyB", "1-30"}, {"KeyC", "1-31"}, {"KeyD", "1-32"},
    {"KeyE", "1-33"}, {"KeyF", "1-34"}, {"KeyG", "1-35"}, {"KeyH", "1-36"},
    {"KeyI", "1-37"}, {"KeyJ", "1-38"}, {"KeyK", "1-39"}, {"KeyL", "1-40"},
    {"KeyM", "1-41"}, {"KeyN", "1-42"}, {"KeyO", "1-43"}, {"KeyP", "1-44"},
    {"KeyQ", "1-45"}, {"KeyR", "1-46"}, {"KeyS", "1-47"}, {"KeyT", "1-48"},
    {"KeyU", "1-49"}, {"KeyV", "1-50"}, {"KeyW", "1-51"}, {"KeyX", "1-52"},
    {"KeyY", "1-53"}, {"KeyZ", "1-54"},
    {"Digit0", "1-7"}, {"Digit1", "1-8"}, {"Digit2", "1-9"}, {"Digit3", "1-10"},
    {"Digit4", "1-11"}, {"Digit5", "1-12"}, {"Digit6", "1-13"}, {"Digit7", "1-14"},
    {"Digit8", "1-15"}, {"Digit9", "1-16"},
    {"ArrowUp", "1-19"}, {"ArrowDown", "1-20"}, {"ArrowLeft", "1-21"}, {"ArrowRight", "1-22"},
    {"Enter", "1-66"}, {"Space", "1-62"}, {"Escape", "1-111"},
    {"Backspace", "1-67"}, {"Delete", "1-112"}, {"Tab", "1-61"},
    {"ShiftLeft", "1-59"}, {"ShiftRight", "1-60"},
    {"ControlLeft", "1-113"}, {"ControlRight", "1-114"},
    {"AltLeft", "1-57"}, {"AltRight", "1-58"},
    {"MetaLeft", "1-117"}, {"MetaRight", "1-118"},
    {"CapsLock", "1-115"}, {"ContextMenu", "1-82"},
    {"Minus", "1-69"}, {"Equal", "1-70"},
    {"BracketLeft", "1-71"}, {"BracketRight", "1-72"},
    {"Backslash", "1-73"}, {"Semicolon", "1-74"},
    {"Quote", "1-75"}, {"Backquote", "1-68"},
    {"Comma", "1-55"}, {"Period", "1-56"}, {"Slash", "1-76"},
    {"Insert", "1-124"}, {"Home", "1-122"}, {"End", "1-123"},
    {"PageUp", "1-92"}, {"PageDown", "1-93"}, {"Pause", "1-121"},
    {"F1", "1-131"}, {"F2", "1-132"}, {"F3", "1-133"}, {"F4", "1-134"},
    {"F5", "1-135"}, {"F6", "1-136"}, {"F7", "1-137"}, {"F8", "1-138"},
    {"F9", "1-139"}, {"F10", "1-140"}, {"F11", "1-141"}, {"F12", "1-142"},
    {"Numpad0", "1-144"}, {"Numpad1", "1-145"}, {"Numpad2", "1-146"},
    {"Numpad3", "1-147"}, {"Numpad4", "1-148"}, {"Numpad5", "1-149"},
    {"Numpad6", "1-150"}, {"Numpad7", "1-151"}, {"Numpad8", "1-152"},
    {"Numpad9", "1-153"}, {"NumpadDivide", "1-154"}, {"NumpadMultiply", "1-155"},
    {"NumpadSubtract", "1-156"}, {"NumpadAdd", "1-157"}, {"NumpadDecimal", "1-158"},
    {"NumpadEnter", "1-160"}, {"NumpadEqual", "1-161"},
};

const char *ppsspp_gamepad_code(const char *pos) {
    if (!pos || !pos[0]) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(k_gamepad_table) / sizeof(k_gamepad_table[0]); i++) {
        if (strcmp(pos, k_gamepad_table[i].name) == 0) {
            return k_gamepad_table[i].code;
        }
    }
    return NULL;
}

const char *ppsspp_keyboard_code(const char *w3c_code) {
    if (!w3c_code || !w3c_code[0]) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(k_keyboard_table) / sizeof(k_keyboard_table[0]); i++) {
        if (strcmp(w3c_code, k_keyboard_table[i].name) == 0) {
            return k_keyboard_table[i].code;
        }
    }
    return NULL;
}

static const char *const k_gamepad_var_suffixes[GIZLET_BTN_COUNT] = {
    "UP", "DOWN", "LEFT", "RIGHT",
    "A", "B", "X", "Y",
    "L1", "R1", "L2", "R2",
    "SELECT", "START", "L3", "R3",
};

static const char *const k_gamepad_defaults[GIZLET_BTN_COUNT] = {
    "dpad_up", "dpad_down", "dpad_left", "dpad_right",
    "east", "south", "north", "west",
    "left_shoulder", "right_shoulder", "left_trigger", "right_trigger",
    "back", "start", "left_stick", "right_stick",
};

static const char *const k_keyboard_var_suffixes[GIZLET_KB_COUNT] = {
    "UP", "DOWN", "LEFT", "RIGHT",
    "A", "B", "X", "Y",
    "L1", "R1", "L2", "R2",
    "SELECT", "START", "L3", "R3",
    "LEFT_STICK_UP", "LEFT_STICK_DOWN", "LEFT_STICK_LEFT", "LEFT_STICK_RIGHT",
    "RIGHT_STICK_UP", "RIGHT_STICK_DOWN", "RIGHT_STICK_LEFT", "RIGHT_STICK_RIGHT",
};

static const char *const k_keyboard_defaults[GIZLET_KB_COUNT] = {
    "ArrowUp,KeyW", "ArrowDown,KeyS", "ArrowLeft,KeyA", "ArrowRight,KeyD",
    "Space,Enter,KeyK", "Backspace,KeyJ", "KeyI", "KeyU",
    "KeyQ", "KeyE", "KeyZ", "KeyC",
    "KeyO", "KeyP", "", "",
    "", "", "", "",
    "KeyR", "KeyF", "", "",
};

static void sanitize_deadzone(const char *raw, char *out, size_t out_sz) {
    if (!raw || !raw[0]) {
        copy_str(out, out_sz, "0.2");
        return;
    }
    int saw_digit = 0;
    int saw_dot = 0;
    for (const char *p = raw; *p; p++) {
        if (isdigit((unsigned char)*p)) {
            saw_digit = 1;
        } else if (*p == '.' && !saw_dot) {
            saw_dot = 1;
        } else {
            copy_str(out, out_sz, "0.2");
            return;
        }
    }
    if (!saw_digit) {
        copy_str(out, out_sz, "0.2");
        return;
    }
    char *end = NULL;
    double v = strtod(raw, &end);
    if (end == raw || *end != '\0' || v < 0.0 || v > 0.9) {
        copy_str(out, out_sz, "0.2");
        return;
    }
    copy_str(out, out_sz, raw);
}

static void unquote_sh_value(const char *raw, char *out, size_t out_sz) {
    size_t len = strlen(raw);
    if (len >= 2 && raw[0] == '\'' && raw[len - 1] == '\'') {
        size_t j = 0;
        for (size_t i = 1; i + 1 < len && j + 1 < out_sz; i++) {
            if (raw[i] == '\'' && i + 4 <= len - 1 &&
                raw[i + 1] == '\\' && raw[i + 2] == '\'' && raw[i + 3] == '\'') {
                out[j++] = '\'';
                i += 3;
            } else {
                out[j++] = raw[i];
            }
        }
        out[j] = '\0';
        return;
    }
    if (len >= 2 && raw[0] == '"' && raw[len - 1] == '"') {
        size_t copy_len = len - 2;
        if (copy_len >= out_sz) {
            copy_len = out_sz - 1;
        }
        memcpy(out, raw + 1, copy_len);
        out[copy_len] = '\0';
        return;
    }
    copy_str(out, out_sz, raw);
}

void ppsspp_parse_input_sh(const char *sh_text, struct ppsspp_input_cfg *out) {
    memset(out, 0, sizeof(*out));
    copy_str(out->deadzone, sizeof(out->deadzone), "0.2");
    for (int i = 0; i < GIZLET_BTN_COUNT; i++) {
        copy_str(out->gamepad[i], PPSSPP_CFG_MAX_STR, k_gamepad_defaults[i]);
    }
    for (int i = 0; i < GIZLET_KB_COUNT; i++) {
        copy_str(out->keyboard[i], PPSSPP_CFG_MAX_STR, k_keyboard_defaults[i]);
    }
    if (!sh_text || !sh_text[0]) {
        return;
    }

    const char *p = sh_text;
    while (*p) {
        const char *nl = strchr(p, '\n');
        size_t line_len = nl ? (size_t)(nl - p) : strlen(p);
        while (line_len > 0 && (p[line_len - 1] == '\r' || p[line_len - 1] == ' ' || p[line_len - 1] == '\t')) {
            line_len--;
        }
        if (line_len > 0 && line_len < 2048) {
            char line[2048];
            memcpy(line, p, line_len);
            line[line_len] = '\0';
            char *eq = strchr(line, '=');
            if (eq) {
                *eq = '\0';
                const char *key = line;
                char val[PPSSPP_CFG_MAX_STR];
                unquote_sh_value(eq + 1, val, sizeof(val));

                if (strcmp(key, "GIZLET_SWAP_AB_RESOLVED") == 0) {
                    out->swap_ab = (strcmp(val, "1") == 0) ? 1 : 0;
                } else if (strcmp(key, "GIZLET_DEADZONE_LEFT") == 0) {
                    sanitize_deadzone(val, out->deadzone, sizeof(out->deadzone));
                } else if (strncmp(key, "GIZLET_GAMEPAD_", 15) == 0) {
                    const char *sfx = key + 15;
                    for (int i = 0; i < GIZLET_BTN_COUNT; i++) {
                        if (strcmp(sfx, k_gamepad_var_suffixes[i]) == 0) {
                            copy_str(out->gamepad[i], PPSSPP_CFG_MAX_STR, val);
                            break;
                        }
                    }
                } else if (strncmp(key, "GIZLET_KEYBOARD_", 16) == 0) {
                    const char *sfx = key + 16;
                    for (int i = 0; i < GIZLET_KB_COUNT; i++) {
                        if (strcmp(sfx, k_keyboard_var_suffixes[i]) == 0) {
                            copy_str(out->keyboard[i], PPSSPP_CFG_MAX_STR, val);
                            break;
                        }
                    }
                }
            }
        }
        if (!nl) {
            break;
        }
        p = nl + 1;
    }
}

static int safe_open_dir_root(const char *path) {
    if (!path || !path[0]) {
        errno = EINVAL;
        return -1;
    }
    char clean[1024];
    size_t len = strlen(path);
    if (len >= sizeof(clean)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    memcpy(clean, path, len + 1);
    while (len > 1 && clean[len - 1] == '/') {
        clean[--len] = '\0';
    }
    return open(clean, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

static int safe_mkdir_open_at(int parent_fd, const char *name) {
    if (!name || !name[0] || strchr(name, '/') != NULL ||
        strcmp(name, ".") == 0 || strcmp(name, "..") == 0) {
        errno = EINVAL;
        return -1;
    }
    if (mkdirat(parent_fd, name, 0755) != 0 && errno != EEXIST) {
        return -1;
    }
    return openat(parent_fd, name, O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
}

static int split_parent_leaf(const char *path, char *dir_out, size_t dir_sz,
                             const char **leaf_out) {
    if (!path || !path[0]) {
        errno = EINVAL;
        return -1;
    }
    const char *slash = strrchr(path, '/');
    if (!slash) {
        copy_str(dir_out, dir_sz, ".");
        *leaf_out = path;
        return 0;
    }
    if (slash[1] == '\0') {
        errno = EINVAL;
        return -1;
    }
    size_t dlen = (size_t)(slash - path);
    if (dlen == 0) {
        copy_str(dir_out, dir_sz, "/");
    } else {
        if (dlen >= dir_sz) {
            errno = ENAMETOOLONG;
            return -1;
        }
        memcpy(dir_out, path, dlen);
        dir_out[dlen] = '\0';
    }
    *leaf_out = slash + 1;
    return 0;
}

static FILE *safe_read_open_at(int dirfd, const char *filename, int *io_err) {
    *io_err = 0;
    int fd = openat(dirfd, filename, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        if (errno == ENOENT) {
            return NULL;
        }
        *io_err = 1;
        return NULL;
    }
    struct stat st;
    if (fstat(fd, &st) != 0 || !S_ISREG(st.st_mode)) {
        close(fd);
        errno = ELOOP;
        *io_err = 1;
        return NULL;
    }
    FILE *in = fdopen(fd, "rb");
    if (!in) {
        close(fd);
        *io_err = 1;
        return NULL;
    }
    return in;
}

static int safe_create_tmp_at(int dirfd, const char *prefix,
                              char *tmp_name, size_t tmp_sz, FILE **out_file) {
    static unsigned counter = 0;
    for (unsigned attempt = 0; attempt < 64; attempt++) {
        unsigned seq = ++counter;
        int n = snprintf(tmp_name, tmp_sz, ".%s.tmp.%ld.%u", prefix, (long)getpid(), seq);
        if (n < 0 || (size_t)n >= tmp_sz) {
            errno = ENAMETOOLONG;
            return -1;
        }
        int fd = openat(dirfd, tmp_name,
                        O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC,
                        0644);
        if (fd >= 0) {
            FILE *f = fdopen(fd, "wb");
            if (!f) {
                int saved = errno;
                close(fd);
                unlinkat(dirfd, tmp_name, 0);
                errno = saved;
                return -1;
            }
            *out_file = f;
            return 0;
        }
        if (errno != EEXIST) {
            return -1;
        }
    }
    errno = EEXIST;
    return -1;
}

static int safe_finish_replace_at(int dirfd, const char *tmp_name,
                                  const char *target_name, FILE *out) {
    int failed = ferror(out) != 0;
    if (fflush(out) != 0) {
        failed = 1;
    }
    if (fclose(out) != 0) {
        failed = 1;
    }
    if (failed) {
        unlinkat(dirfd, tmp_name, 0);
        return -1;
    }
    struct stat st;
    if (fstatat(dirfd, target_name, &st, AT_SYMLINK_NOFOLLOW) == 0 && !S_ISREG(st.st_mode)) {
        unlinkat(dirfd, tmp_name, 0);
        errno = ELOOP;
        return -1;
    }
    if (renameat(dirfd, tmp_name, dirfd, target_name) != 0) {
        unlinkat(dirfd, tmp_name, 0);
        return -1;
    }
    return 0;
}

static void trim_ws(char *s) {
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\n' || s[len - 1] == '\r' || s[len - 1] == ' ' || s[len - 1] == '\t')) {
        s[--len] = '\0';
    }
    size_t start = 0;
    while (s[start] == ' ' || s[start] == '\t') {
        start++;
    }
    if (start > 0) {
        memmove(s, s + start, len - start + 1);
    }
}

/*
 * Look up the first occurrence of key in [section] inside an INI file.
 * Returns:
 *   1  if found and value copied into out
 *   2  if found but line/value exceeded buffer capacity (treated as non-default)
 *   0  if file or key does not exist
 *  -1  on I/O or symlink error
 */
static int get_ini_key_at(int dirfd, const char *filename, const char *section,
                          const char *key, char *out, size_t out_sz) {
    if (out && out_sz > 0) {
        out[0] = '\0';
    }
    int open_err = 0;
    FILE *in = safe_read_open_at(dirfd, filename, &open_err);
    if (open_err) {
        return -1;
    }
    if (!in) {
        return 0;
    }

    int in_sec = 0;
    size_t key_len = strlen(key);
    char buf[4096];
    size_t idx = 0;
    int rc = 0;

    while (fgets(buf, sizeof(buf), in)) {
        size_t raw_len = strlen(buf);
        int truncated = (raw_len == sizeof(buf) - 1 && buf[raw_len - 1] != '\n' && !feof(in));
        if (truncated) {
            int ch;
            while ((ch = fgetc(in)) != '\n' && ch != EOF) {}
        }
        if (idx == 0 && (unsigned char)buf[0] == 0xEF &&
            (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
            memmove(buf, buf + 3, strlen(buf + 3) + 1);
        }
        idx++;
        trim_ws(buf);
        size_t len = strlen(buf);
        if (len >= 2 && buf[0] == '[' && buf[len - 1] == ']' && !truncated) {
            buf[len - 1] = '\0';
            in_sec = (strcmp(buf + 1, section) == 0);
            continue;
        }
        if (truncated && buf[0] == '[') {
            in_sec = 0;
            continue;
        }
        if (in_sec && strncmp(buf, key, key_len) == 0) {
            const char *after = buf + key_len;
            while (*after == ' ' || *after == '\t') {
                after++;
            }
            if (*after == '=') {
                if (truncated) {
                    rc = 2;
                    break;
                }
                char val_tmp[4096];
                copy_str(val_tmp, sizeof(val_tmp), after + 1);
                trim_ws(val_tmp);
                if (out && out_sz > 0) {
                    if (strlen(val_tmp) >= out_sz) {
                        rc = 2;
                        break;
                    }
                    copy_str(out, out_sz, val_tmp);
                }
                rc = 1;
                break;
            }
        }
    }

    int read_err = ferror(in) != 0;
    if (fclose(in) != 0 || read_err) {
        if (out && out_sz > 0) {
            out[0] = '\0';
        }
        return -1;
    }
    return rc;
}

static int set_ini_key_at(int dirfd, const char *filename, const char *section,
                          const char *key, const char *value, int only_if_missing) {
    int open_err = 0;
    FILE *in = safe_read_open_at(dirfd, filename, &open_err);
    if (open_err) {
        return -1;
    }

    char **lines = NULL;
    size_t n_lines = 0;
    size_t cap_lines = 0;
    int has_bom = 0;
    int rc = -1;

    if (in) {
        char buf[4096];
        size_t idx = 0;
        while (fgets(buf, sizeof(buf), in)) {
            if (idx == 0 && (unsigned char)buf[0] == 0xEF &&
                (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
                has_bom = 1;
                memmove(buf, buf + 3, strlen(buf + 3) + 1);
            }
            size_t l = strlen(buf);
            while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) {
                buf[--l] = '\0';
            }
            if (n_lines == cap_lines) {
                cap_lines = cap_lines ? cap_lines * 2 : 64;
                char **next = realloc(lines, cap_lines * sizeof(char *));
                if (!next) {
                    fclose(in);
                    goto cleanup;
                }
                lines = next;
            }
            lines[n_lines] = strdup(buf);
            if (!lines[n_lines]) {
                fclose(in);
                goto cleanup;
            }
            n_lines++;
            idx++;
        }
        int read_err = ferror(in) != 0;
        if (fclose(in) != 0 || read_err) {
            goto cleanup;
        }
    }

    int in_sec = 0;
    int found_sec = 0;
    int updated = 0;
    size_t insert_at = n_lines;
    size_t key_len = strlen(key);

    for (size_t i = 0; i < n_lines; i++) {
        char tmp[4096];
        copy_str(tmp, sizeof(tmp), lines[i]);
        trim_ws(tmp);
        if (tmp[0] == '[' && tmp[strlen(tmp) - 1] == ']') {
            if (in_sec && !updated) {
                insert_at = i;
            }
            tmp[strlen(tmp) - 1] = '\0';
            in_sec = (strcmp(tmp + 1, section) == 0);
            if (in_sec) {
                found_sec = 1;
                insert_at = i + 1;
            }
            continue;
        }
        if (in_sec) {
            if (tmp[0] != '\0' && tmp[0] != '#' && tmp[0] != ';') {
                insert_at = i + 1;
            }
            if (!updated && strncmp(tmp, key, key_len) == 0) {
                const char *after = tmp + key_len;
                while (*after == ' ' || *after == '\t') {
                    after++;
                }
                if (*after == '=') {
                    if (only_if_missing) {
                        rc = 0;
                        goto cleanup;
                    }
                    size_t needed = strlen(key) + strlen(value) + 8;
                    char *repl = malloc(needed);
                    if (!repl) {
                        goto cleanup;
                    }
                    snprintf(repl, needed, "%s = %s", key, value);
                    free(lines[i]);
                    lines[i] = repl;
                    updated = 1;
                }
            }
        }
    }

    char tmp_name[256];
    FILE *out = NULL;
    if (safe_create_tmp_at(dirfd, "ppsspp_ini", tmp_name, sizeof(tmp_name), &out) != 0) {
        goto cleanup;
    }

    int write_err = 0;
    if (has_bom && fwrite("\xEF\xBB\xBF", 1, 3, out) != 3) {
        write_err = 1;
    }

    for (size_t i = 0; !write_err && i <= n_lines; i++) {
        if (!updated && found_sec && i == insert_at) {
            if (fprintf(out, "%s = %s\n", key, value) < 0) {
                write_err = 1;
                break;
            }
            updated = 1;
        }
        if (i < n_lines) {
            if (fprintf(out, "%s\n", lines[i]) < 0) {
                write_err = 1;
                break;
            }
        }
    }
    if (!write_err && !found_sec) {
        if (n_lines > 0 && lines[n_lines - 1][0] != '\0') {
            if (fputc('\n', out) == EOF) {
                write_err = 1;
            }
        }
        if (!write_err && fprintf(out, "[%s]\n%s = %s\n", section, key, value) < 0) {
            write_err = 1;
        }
    }

    if (write_err) {
        fclose(out);
        unlinkat(dirfd, tmp_name, 0);
        goto cleanup;
    }
    rc = safe_finish_replace_at(dirfd, tmp_name, filename, out);

cleanup:
    for (size_t k = 0; k < n_lines; k++) {
        free(lines[k]);
    }
    free(lines);
    return rc;
}

int ppsspp_set_ini_key(const char *path, const char *section, const char *key,
                       const char *value, int only_if_missing) {
    char dir_path[1024];
    const char *leaf = NULL;
    if (split_parent_leaf(path, dir_path, sizeof(dir_path), &leaf) != 0) {
        return -1;
    }
    int dirfd = safe_open_dir_root(dir_path);
    if (dirfd < 0) {
        return -1;
    }
    int rc = set_ini_key_at(dirfd, leaf, section, key, value, only_if_missing);
    close(dirfd);
    return rc;
}

#define MAX_BINDINGS_PER_KEY 16
#define MAX_USED_CODES 256

struct mapping_builder {
    char val[512];
    char seen[MAX_BINDINGS_PER_KEY][32];
    size_t n_seen;
};

struct used_codes {
    char codes[MAX_USED_CODES][32];
    size_t count;
};

static void record_used(struct used_codes *used, const char *code) {
    if (!code || !code[0]) {
        return;
    }
    for (size_t i = 0; i < used->count; i++) {
        if (strcmp(used->codes[i], code) == 0) {
            return;
        }
    }
    if (used->count < MAX_USED_CODES) {
        copy_str(used->codes[used->count++], 32, code);
    }
}

static int is_code_used(const struct used_codes *used, const char *code) {
    for (size_t i = 0; i < used->count; i++) {
        if (strcmp(used->codes[i], code) == 0) {
            return 1;
        }
    }
    return 0;
}

static void mb_add_code(struct mapping_builder *mb, struct used_codes *used, const char *code) {
    if (!code || !code[0]) {
        return;
    }
    for (size_t i = 0; i < mb->n_seen; i++) {
        if (strcmp(mb->seen[i], code) == 0) {
            return;
        }
    }
    if (mb->n_seen < MAX_BINDINGS_PER_KEY) {
        copy_str(mb->seen[mb->n_seen++], 32, code);
    }
    if (mb->val[0]) {
        strncat(mb->val, ",", sizeof(mb->val) - strlen(mb->val) - 1);
    }
    strncat(mb->val, code, sizeof(mb->val) - strlen(mb->val) - 1);
    record_used(used, code);
}

static void mb_add_csv(struct mapping_builder *mb, struct used_codes *used,
                       const char *csv, const char *(*lookup)(const char *)) {
    if (!csv || !csv[0]) {
        return;
    }
    char copy[PPSSPP_CFG_MAX_STR];
    copy_str(copy, sizeof(copy), csv);
    char *tok = copy;
    while (tok && *tok) {
        char *comma = strchr(tok, ',');
        if (comma) {
            *comma = '\0';
        }
        trim_ws(tok);
        const char *code = lookup(tok);
        if (code) {
            mb_add_code(mb, used, code);
        }
        tok = comma ? (comma + 1) : NULL;
    }
}

enum {
    CTRL_IDX_UP = 0,
    CTRL_IDX_DOWN,
    CTRL_IDX_LEFT,
    CTRL_IDX_RIGHT,
    CTRL_IDX_CIRCLE,
    CTRL_IDX_CROSS,
    CTRL_IDX_SQUARE,
    CTRL_IDX_TRIANGLE,
    CTRL_IDX_START,
    CTRL_IDX_SELECT,
    CTRL_IDX_L,
    CTRL_IDX_R,
    CTRL_IDX_AN_UP,
    CTRL_IDX_AN_DOWN,
    CTRL_IDX_AN_LEFT,
    CTRL_IDX_AN_RIGHT,
    CTRL_IDX_RAN_UP,
    CTRL_IDX_RAN_DOWN,
    CTRL_IDX_RAN_LEFT,
    CTRL_IDX_RAN_RIGHT,
    CTRL_IDX_PAUSE,
    CTRL_IDX_FF,
    CTRL_IDX_COUNT
};

static const char *const k_ppsspp_ctrl_names[CTRL_IDX_COUNT] = {
    "Up", "Down", "Left", "Right",
    "Circle", "Cross", "Square", "Triangle",
    "Start", "Select", "L", "R",
    "An.Up", "An.Down", "An.Left", "An.Right",
    "RightAn.Up", "RightAn.Down", "RightAn.Left", "RightAn.Right",
    "Pause", "Fast-forward",
};

static int find_managed_ctrl(const char *key) {
    for (int i = 0; i < CTRL_IDX_COUNT; i++) {
        if (strcmp(key, k_ppsspp_ctrl_names[i]) == 0) {
            return i;
        }
    }
    return -1;
}

static int write_ctrl_line(FILE *out, const char *key, const char *val) {
    if (val && val[0]) {
        return fprintf(out, "%s = %s\n", key, val) < 0 ? -1 : 0;
    }
    return fprintf(out, "%s =\n", key) < 0 ? -1 : 0;
}

static int write_controls_ini_at(int dirfd, const char *filename,
                                 const struct ppsspp_input_cfg *cfg) {
    struct mapping_builder mbs[CTRL_IDX_COUNT];
    memset(mbs, 0, sizeof(mbs));
    struct used_codes used;
    memset(&used, 0, sizeof(used));

    const int circle_btn = cfg->swap_ab ? GIZLET_BTN_B : GIZLET_BTN_A;
    const int cross_btn = cfg->swap_ab ? GIZLET_BTN_A : GIZLET_BTN_B;
    const int circle_kb = cfg->swap_ab ? GIZLET_KB_B : GIZLET_KB_A;
    const int cross_kb = cfg->swap_ab ? GIZLET_KB_A : GIZLET_KB_B;

    const struct {
        int ctrl_idx;
        int btn;
        int kb;
    } button_map[] = {
        {CTRL_IDX_UP, GIZLET_BTN_UP, GIZLET_KB_UP},
        {CTRL_IDX_DOWN, GIZLET_BTN_DOWN, GIZLET_KB_DOWN},
        {CTRL_IDX_LEFT, GIZLET_BTN_LEFT, GIZLET_KB_LEFT},
        {CTRL_IDX_RIGHT, GIZLET_BTN_RIGHT, GIZLET_KB_RIGHT},
        {CTRL_IDX_CIRCLE, circle_btn, circle_kb},
        {CTRL_IDX_CROSS, cross_btn, cross_kb},
        {CTRL_IDX_SQUARE, GIZLET_BTN_Y, GIZLET_KB_Y},
        {CTRL_IDX_TRIANGLE, GIZLET_BTN_X, GIZLET_KB_X},
        {CTRL_IDX_START, GIZLET_BTN_START, GIZLET_KB_START},
        {CTRL_IDX_SELECT, GIZLET_BTN_SELECT, GIZLET_KB_SELECT},
        {CTRL_IDX_L, GIZLET_BTN_L1, GIZLET_KB_L1},
        {CTRL_IDX_R, GIZLET_BTN_R1, GIZLET_KB_R1},
    };
    for (size_t i = 0; i < sizeof(button_map) / sizeof(button_map[0]); i++) {
        int idx = button_map[i].ctrl_idx;
        mb_add_csv(&mbs[idx], &used, cfg->gamepad[button_map[i].btn], ppsspp_gamepad_code);
        mb_add_csv(&mbs[idx], &used, cfg->keyboard[button_map[i].kb], ppsspp_keyboard_code);
    }

    const struct {
        int ctrl_idx;
        const char *axis_code;
        int kb;
    } axis_map[] = {
        {CTRL_IDX_AN_UP, "10-4003", GIZLET_KB_LSTICK_UP},
        {CTRL_IDX_AN_DOWN, "10-4002", GIZLET_KB_LSTICK_DOWN},
        {CTRL_IDX_AN_LEFT, "10-4001", GIZLET_KB_LSTICK_LEFT},
        {CTRL_IDX_AN_RIGHT, "10-4000", GIZLET_KB_LSTICK_RIGHT},
        {CTRL_IDX_RAN_UP, "10-4029", GIZLET_KB_RSTICK_UP},
        {CTRL_IDX_RAN_DOWN, "10-4028", GIZLET_KB_RSTICK_DOWN},
        {CTRL_IDX_RAN_LEFT, "10-4023", GIZLET_KB_RSTICK_LEFT},
        {CTRL_IDX_RAN_RIGHT, "10-4022", GIZLET_KB_RSTICK_RIGHT},
    };
    for (size_t i = 0; i < sizeof(axis_map) / sizeof(axis_map[0]); i++) {
        int idx = axis_map[i].ctrl_idx;
        mb_add_code(&mbs[idx], &used, axis_map[i].axis_code);
        mb_add_csv(&mbs[idx], &used, cfg->keyboard[axis_map[i].kb], ppsspp_keyboard_code);
    }

    /* Fn/Guide belongs to Gizlet OS. Pause uses L2 and the keyboard shortcuts. */
    mb_add_csv(&mbs[CTRL_IDX_PAUSE], &used, cfg->gamepad[GIZLET_BTN_L2], ppsspp_gamepad_code);
    mb_add_csv(&mbs[CTRL_IDX_PAUSE], &used, cfg->keyboard[GIZLET_KB_L2], ppsspp_keyboard_code);
    if (!is_code_used(&used, "1-111")) {
        mb_add_code(&mbs[CTRL_IDX_PAUSE], &used, "1-111");
    }

    /* Fast-forward: R2 + keyboard R2 + Tab (1-61 if unused). */
    mb_add_csv(&mbs[CTRL_IDX_FF], &used, cfg->gamepad[GIZLET_BTN_R2], ppsspp_gamepad_code);
    mb_add_csv(&mbs[CTRL_IDX_FF], &used, cfg->keyboard[GIZLET_KB_R2], ppsspp_keyboard_code);
    if (!is_code_used(&used, "1-61")) {
        mb_add_code(&mbs[CTRL_IDX_FF], &used, "1-61");
    }

    int open_err = 0;
    FILE *in = safe_read_open_at(dirfd, filename, &open_err);
    if (open_err) {
        return -1;
    }

    char tmp_name[256];
    FILE *out = NULL;
    if (safe_create_tmp_at(dirfd, "controls_ini", tmp_name, sizeof(tmp_name), &out) != 0) {
        if (in) fclose(in);
        return -1;
    }

    int write_err = (fwrite("\xEF\xBB\xBF", 1, 3, out) != 3);

    int emitted[CTRL_IDX_COUNT];
    memset(emitted, 0, sizeof(emitted));
    int in_sec = 0;
    int saw_sec = 0;

    if (in) {
        char buf[4096];
        size_t idx = 0;
        while (!write_err && fgets(buf, sizeof(buf), in)) {
            if (idx == 0 && (unsigned char)buf[0] == 0xEF &&
                (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
                memmove(buf, buf + 3, strlen(buf + 3) + 1);
            }
            idx++;
            size_t l = strlen(buf);
            while (l > 0 && (buf[l - 1] == '\n' || buf[l - 1] == '\r')) {
                buf[--l] = '\0';
            }
            char trimmed[4096];
            copy_str(trimmed, sizeof(trimmed), buf);
            trim_ws(trimmed);
            if (trimmed[0] == '[' && trimmed[strlen(trimmed) - 1] == ']') {
                if (in_sec) {
                    for (int k = 0; k < CTRL_IDX_COUNT; k++) {
                        if (!emitted[k]) {
                            if (write_ctrl_line(out, k_ppsspp_ctrl_names[k], mbs[k].val) != 0) {
                                write_err = 1;
                                break;
                            }
                            emitted[k] = 1;
                        }
                    }
                    if (write_err) break;
                }
                trimmed[strlen(trimmed) - 1] = '\0';
                in_sec = (strcmp(trimmed + 1, "ControlMapping") == 0);
                if (in_sec) saw_sec = 1;
                if (fprintf(out, "%s\n", buf) < 0) {
                    write_err = 1;
                    break;
                }
                continue;
            }
            if (in_sec) {
                char *eq = strchr(trimmed, '=');
                if (eq) {
                    *eq = '\0';
                    trim_ws(trimmed);
                    int m = find_managed_ctrl(trimmed);
                    if (m >= 0) {
                        if (!emitted[m]) {
                            if (write_ctrl_line(out, k_ppsspp_ctrl_names[m], mbs[m].val) != 0) {
                                write_err = 1;
                                break;
                            }
                            emitted[m] = 1;
                        }
                        continue;
                    }
                }
            }
            if (fprintf(out, "%s\n", buf) < 0) {
                write_err = 1;
                break;
            }
        }
        int read_err = ferror(in) != 0;
        if (fclose(in) != 0 || read_err) {
            write_err = 1;
        }
    }

    if (!write_err && !saw_sec) {
        if (fprintf(out, "[ControlMapping]\n") < 0) {
            write_err = 1;
        }
    }
    for (int k = 0; !write_err && k < CTRL_IDX_COUNT; k++) {
        if (!emitted[k]) {
            if (write_ctrl_line(out, k_ppsspp_ctrl_names[k], mbs[k].val) != 0) {
                write_err = 1;
                break;
            }
        }
    }

    if (write_err) {
        fclose(out);
        unlinkat(dirfd, tmp_name, 0);
        return -1;
    }
    return safe_finish_replace_at(dirfd, tmp_name, filename, out);
}

int ppsspp_write_controls_ini(const char *path, const struct ppsspp_input_cfg *cfg) {
    char dir_path[1024];
    const char *leaf = NULL;
    if (split_parent_leaf(path, dir_path, sizeof(dir_path), &leaf) != 0) {
        return -1;
    }
    int dirfd = safe_open_dir_root(dir_path);
    if (dirfd < 0) {
        return -1;
    }
    int rc = write_controls_ini_at(dirfd, leaf, cfg);
    close(dirfd);
    return rc;
}

static int is_valid_compat_token(const char *tok, size_t len) {
    if (len == 0 || len > 128 || tok[0] == '.') {
        return 0;
    }
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)tok[i];
        if (!(isalnum(c) || c == ',' || c == '.' || c == '_' || c == '-' || c == '+')) {
            return 0;
        }
    }
    return 1;
}

static int regular_file_exists_at(int dirfd, const char *filename) {
    int fd = openat(dirfd, filename, O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (fd < 0) {
        return 0;
    }
    struct stat st;
    int ok = (fstat(fd, &st) == 0 && S_ISREG(st.st_mode));
    close(fd);
    return ok;
}

static int select_profile_at(int prof_fd,
                             const char *compatible_buf, size_t compatible_len,
                             char *out_name, size_t out_sz) {
    if (out_name && out_sz > 0) {
        out_name[0] = '\0';
    }
    int matched = 0;
    if (compatible_buf && compatible_len > 0) {
        size_t i = 0;
        while (i < compatible_len) {
            while (i < compatible_len &&
                   (compatible_buf[i] == '\0' || compatible_buf[i] == '\n' ||
                    compatible_buf[i] == '\r' || compatible_buf[i] == ':')) {
                i++;
            }
            if (i >= compatible_len) {
                break;
            }
            size_t start = i;
            while (i < compatible_len &&
                   compatible_buf[i] != '\0' && compatible_buf[i] != '\n' &&
                   compatible_buf[i] != '\r' && compatible_buf[i] != ':') {
                i++;
            }
            size_t len = i - start;
            if (!is_valid_compat_token(compatible_buf + start, len)) {
                continue;
            }
            char cand[160];
            int n = snprintf(cand, sizeof(cand), "%.*s.ini", (int)len, compatible_buf + start);
            if (n > 0 && (size_t)n < sizeof(cand) && regular_file_exists_at(prof_fd, cand)) {
                if (out_name && out_sz > 0) {
                    copy_str(out_name, out_sz, cand);
                }
                matched = 1;
                break;
            }
        }
    }

    if (!matched && regular_file_exists_at(prof_fd, "default.ini")) {
        if (out_name && out_sz > 0) {
            copy_str(out_name, out_sz, "default.ini");
        }
        matched = 1;
    }

    return matched;
}

int ppsspp_select_profile(const char *profiles_dir,
                          const char *compatible_buf, size_t compatible_len,
                          char *out_name, size_t out_sz) {
    if (out_name && out_sz > 0) {
        out_name[0] = '\0';
    }
    if (!profiles_dir || !profiles_dir[0]) {
        return 0;
    }
    int prof_fd = safe_open_dir_root(profiles_dir);
    if (prof_fd < 0) {
        return 0;
    }
    int matched = select_profile_at(prof_fd, compatible_buf, compatible_len, out_name, out_sz);
    close(prof_fd);
    return matched;
}

#define PPSSPP_PROFILE_STAMP_FILE ".gizlet-profile"

struct profile_entry {
    char *section;
    char *key;
    char *value;
};

struct profile_data {
    char revision[64];
    struct profile_entry *entries;
    size_t count;
    size_t cap;
};

static void profile_data_free(struct profile_data *pd) {
    if (!pd) {
        return;
    }
    for (size_t i = 0; i < pd->count; i++) {
        free(pd->entries[i].section);
        free(pd->entries[i].key);
        free(pd->entries[i].value);
    }
    free(pd->entries);
    pd->entries = NULL;
    pd->count = 0;
    pd->cap = 0;
}

static int is_valid_profile_revision(const char *rev) {
    if (!rev || !rev[0]) {
        return 0;
    }
    size_t len = strlen(rev);
    if (len > 32) {
        return 0;
    }
    for (size_t i = 0; i < len; i++) {
        unsigned char c = (unsigned char)rev[i];
        if (!(isalnum(c) || c == '.' || c == '_' || c == '-')) {
            return 0;
        }
    }
    return 1;
}

static int load_profile_at(int prof_fd, const char *profile_name, struct profile_data *out_prof) {
    memset(out_prof, 0, sizeof(*out_prof));
    copy_str(out_prof->revision, sizeof(out_prof->revision), "1");

    int io_err = 0;
    FILE *in = safe_read_open_at(prof_fd, profile_name, &io_err);
    if (!in || io_err) {
        return -1;
    }

    char section[256] = "";
    char buf[4096];
    size_t line_no = 0;
    int rc = 0;

    while (fgets(buf, sizeof(buf), in)) {
        size_t raw_len = strlen(buf);
        if (raw_len == sizeof(buf) - 1 && buf[raw_len - 1] != '\n' && !feof(in)) {
            rc = -1;
            break;
        }
        if (line_no == 0 && (unsigned char)buf[0] == 0xEF &&
            (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
            memmove(buf, buf + 3, strlen(buf + 3) + 1);
        }
        line_no++;
        trim_ws(buf);
        if (buf[0] == '\0' || buf[0] == '#' || buf[0] == ';') {
            continue;
        }
        size_t len = strlen(buf);
        if (buf[0] == '[' && buf[len - 1] == ']') {
            buf[len - 1] = '\0';
            char sec_tmp[256];
            copy_str(sec_tmp, sizeof(sec_tmp), buf + 1);
            trim_ws(sec_tmp);
            if (!sec_tmp[0]) {
                rc = -1;
                break;
            }
            copy_str(section, sizeof(section), sec_tmp);
            continue;
        }
        if (!section[0]) {
            rc = -1;
            break;
        }
        char *eq = strchr(buf, '=');
        if (!eq) {
            rc = -1;
            break;
        }
        *eq = '\0';
        char *key = buf;
        char *val = eq + 1;
        trim_ws(key);
        trim_ws(val);
        if (!key[0]) {
            rc = -1;
            break;
        }
        if (strcmp(section, "GizletProfile") == 0) {
            if (strcmp(key, "Revision") == 0) {
                if (!is_valid_profile_revision(val)) {
                    rc = -1;
                    break;
                }
                copy_str(out_prof->revision, sizeof(out_prof->revision), val);
                continue;
            }
            rc = -1;
            break;
        }
        if (out_prof->count == out_prof->cap) {
            size_t next_cap = out_prof->cap ? out_prof->cap * 2 : 16;
            struct profile_entry *next = realloc(out_prof->entries, next_cap * sizeof(*next));
            if (!next) {
                rc = -1;
                break;
            }
            out_prof->entries = next;
            out_prof->cap = next_cap;
        }
        char *sdup = strdup(section);
        char *kdup = strdup(key);
        char *vdup = strdup(val);
        if (!sdup || !kdup || !vdup) {
            free(sdup);
            free(kdup);
            free(vdup);
            rc = -1;
            break;
        }
        out_prof->entries[out_prof->count].section = sdup;
        out_prof->entries[out_prof->count].key = kdup;
        out_prof->entries[out_prof->count].value = vdup;
        out_prof->count++;
    }

    if (ferror(in) != 0) {
        rc = -1;
    }
    if (fclose(in) != 0) {
        rc = -1;
    }
    if (rc != 0) {
        profile_data_free(out_prof);
    }
    return rc;
}

static int read_profile_stamp_at(int sys_fd, char *out, size_t out_sz) {
    if (out && out_sz > 0) {
        out[0] = '\0';
    }
    int io_err = 0;
    FILE *in = safe_read_open_at(sys_fd, PPSSPP_PROFILE_STAMP_FILE, &io_err);
    if (io_err) {
        return -1;
    }
    if (!in) {
        return 0;
    }

    char buf[256];
    size_t n = fread(buf, 1, sizeof(buf) - 1, in);
    int read_err = ferror(in) != 0;
    int extra = (n == sizeof(buf) - 1 && fgetc(in) != EOF);
    if (ferror(in) != 0) {
        read_err = 1;
    }
    if (fclose(in) != 0 || read_err) {
        return -1;
    }
    if (extra || memchr(buf, '\0', n) != NULL) {
        return 1;
    }
    buf[n] = '\0';
    if (n >= 3 && (unsigned char)buf[0] == 0xEF &&
        (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
        memmove(buf, buf + 3, strlen(buf + 3) + 1);
    }
    trim_ws(buf);
    if (out && out_sz > 0) {
        copy_str(out, out_sz, buf);
    }
    return 1;
}

static int write_profile_stamp_at(int sys_fd, const char *stamp) {
    char tmp_name[256];
    FILE *out = NULL;
    if (safe_create_tmp_at(sys_fd, "gizlet_profile", tmp_name, sizeof(tmp_name), &out) != 0) {
        return -1;
    }
    if (fprintf(out, "%s\n", stamp) < 0) {
        fclose(out);
        unlinkat(sys_fd, tmp_name, 0);
        return -1;
    }
    return safe_finish_replace_at(sys_fd, tmp_name, PPSSPP_PROFILE_STAMP_FILE, out);
}

/*
 * Parse the previously applied revision when cur_stamp matches "<profile_name>:<digits>".
 * Returns 0 when no stamp existed, the profile name changed, or the revision is not numeric.
 */
static unsigned long parse_applied_profile_rev(const char *profile_name, const char *cur_stamp) {
    if (!profile_name || !cur_stamp || !cur_stamp[0]) {
        return 0;
    }
    size_t plen = strlen(profile_name);
    if (strncmp(cur_stamp, profile_name, plen) != 0 || cur_stamp[plen] != ':') {
        return 0;
    }
    const char *rev_str = cur_stamp + plen + 1;
    if (!isdigit((unsigned char)rev_str[0])) {
        return 0;
    }
    unsigned long rev = 0;
    for (const char *p = rev_str; *p; p++) {
        if (!isdigit((unsigned char)*p)) {
            return 0;
        }
        unsigned long digit = (unsigned long)(*p - '0');
        if (rev > (ULONG_MAX - digit) / 10UL) {
            return 0;
        }
        rev = rev * 10UL + digit;
    }
    return rev;
}

/*
 * Keys that PPSSPP 2.0 writes with desktop-oriented upstream defaults on first run.
 * During a one-time profile migration (when .gizlet-profile is absent or differs from
 * the selected <profile>:<revision>), only keys introduced AFTER the previously stamped
 * revision of the same profile (prev_rev) are eligible, and ONLY if they still hold
 * PPSSPP 2.0's untouched upstream default; any user-customized value (including settings
 * the user explicitly reverted after an earlier profile revision) is preserved.
 */
static int is_upstream_default_migratable(const char *section, const char *key,
                                          const char *cur_val, int frameskip_pair_untouched,
                                          unsigned long prev_rev) {
    if (strcmp(section, "Graphics") != 0) {
        return 0;
    }
    if (strcmp(key, "AnisotropyLevel") == 0) {
        return prev_rev < 1UL && strcmp(cur_val, "4") == 0;
    }
    if (strcmp(key, "VerticalSync") == 0) {
        return prev_rev < 1UL && ci_equals(cur_val, "True");
    }
    if (strcmp(key, "BloomHack") == 0) {
        return prev_rev < 1UL && strcmp(cur_val, "0") == 0;
    }
    if (strcmp(key, "DepthRasterMode") == 0) {
        return prev_rev < 2UL && strcmp(cur_val, "0") == 0;
    }
    if (strcmp(key, "FrameSkip") == 0) {
        return prev_rev < 1UL && frameskip_pair_untouched && strcmp(cur_val, "0") == 0;
    }
    if (strcmp(key, "AutoFrameSkip") == 0) {
        return prev_rev < 1UL && frameskip_pair_untouched && ci_equals(cur_val, "False");
    }
    return 0;
}

static int apply_profile_at(int sys_fd, int prof_fd, const char *profile_name) {
    struct profile_data prof;
    if (load_profile_at(prof_fd, profile_name, &prof) != 0) {
        return -1;
    }

    char expected_stamp[256];
    int sn = snprintf(expected_stamp, sizeof(expected_stamp), "%s:%s", profile_name, prof.revision);
    if (sn < 0 || (size_t)sn >= sizeof(expected_stamp)) {
        profile_data_free(&prof);
        return -1;
    }

    char cur_stamp[256];
    int stamp_rc = read_profile_stamp_at(sys_fd, cur_stamp, sizeof(cur_stamp));
    if (stamp_rc < 0) {
        profile_data_free(&prof);
        return -1;
    }

    int migrate = (stamp_rc == 0 || strcmp(cur_stamp, expected_stamp) != 0);
    unsigned long prev_rev = (stamp_rc > 0) ? parse_applied_profile_rev(profile_name, cur_stamp) : 0UL;
    int frameskip_pair_untouched = 0;
    int rc = 0;

    if (migrate && prev_rev < 1UL) {
        /* Snapshot FrameSkip & AutoFrameSkip together before modifying either key so
           user customization of either half (e.g. FrameSkip = 2 with AutoFrameSkip = False)
           preserves both halves untouched. */
        char fs_val[64];
        char afs_val[64];
        int fs_rc = get_ini_key_at(sys_fd, "ppsspp.ini", "Graphics", "FrameSkip",
                                   fs_val, sizeof(fs_val));
        int afs_rc = get_ini_key_at(sys_fd, "ppsspp.ini", "Graphics", "AutoFrameSkip",
                                    afs_val, sizeof(afs_val));
        if (fs_rc < 0 || afs_rc < 0) {
            profile_data_free(&prof);
            return -1;
        }
        int fs_untouched = (fs_rc == 0) || (fs_rc == 1 && strcmp(fs_val, "0") == 0);
        int afs_untouched = (afs_rc == 0) || (afs_rc == 1 && ci_equals(afs_val, "False"));
        frameskip_pair_untouched = fs_untouched && afs_untouched;
    }

    for (size_t i = 0; i < prof.count; i++) {
        const struct profile_entry *e = &prof.entries[i];
        if (!migrate) {
            if (set_ini_key_at(sys_fd, "ppsspp.ini", e->section, e->key, e->value, 1) != 0) {
                rc = -1;
                break;
            }
            continue;
        }

        char cur_val[512];
        int cur_rc = get_ini_key_at(sys_fd, "ppsspp.ini", e->section, e->key,
                                    cur_val, sizeof(cur_val));
        if (cur_rc < 0) {
            rc = -1;
            break;
        }
        if (cur_rc == 0) {
            if (set_ini_key_at(sys_fd, "ppsspp.ini", e->section, e->key, e->value, 1) != 0) {
                rc = -1;
                break;
            }
        } else if (cur_rc == 1 &&
                   is_upstream_default_migratable(e->section, e->key, cur_val,
                                                  frameskip_pair_untouched, prev_rev) &&
                   strcmp(cur_val, e->value) != 0) {
            if (set_ini_key_at(sys_fd, "ppsspp.ini", e->section, e->key, e->value, 0) != 0) {
                rc = -1;
                break;
            }
        }
    }

    if (rc == 0 && migrate) {
        if (write_profile_stamp_at(sys_fd, expected_stamp) != 0) {
            rc = -1;
        }
    }

    profile_data_free(&prof);
    return rc;
}

int ppsspp_apply_save_config_with_profiles(const char *save_dir,
                                           const char *browse_dir,
                                           const char *gizlet_lang,
                                           const char *input_sh_text,
                                           const char *profiles_dir,
                                           const char *compatible_buf,
                                           size_t compatible_len,
                                           char *selected_profile,
                                           size_t selected_profile_sz) {
    if (selected_profile && selected_profile_sz > 0) {
        selected_profile[0] = '\0';
    }
    int save_fd = safe_open_dir_root(save_dir);
    if (save_fd < 0) return -1;

    int psp_fd = safe_mkdir_open_at(save_fd, "PSP");
    close(save_fd);
    if (psp_fd < 0) return -1;

    int sys_fd = safe_mkdir_open_at(psp_fd, "SYSTEM");
    int savedata_fd = safe_mkdir_open_at(psp_fd, "SAVEDATA");
    int state_fd = safe_mkdir_open_at(psp_fd, "PPSSPP_STATE");
    close(psp_fd);
    if (savedata_fd >= 0) close(savedata_fd);
    if (state_fd >= 0) close(state_fd);
    if (sys_fd < 0 || savedata_fd < 0 || state_fd < 0) {
        if (sys_fd >= 0) close(sys_fd);
        return -1;
    }

    struct ppsspp_input_cfg cfg;
    ppsspp_parse_input_sh(input_sh_text, &cfg);

    const char *lang = ppsspp_lang_from_env(gizlet_lang);
    const char *button_pref = cfg.swap_ab ? "1" : "0";
    const char *browse = (browse_dir && browse_dir[0]) ? browse_dir : "/game/";

    int rc = -1;
    /* Mandatory Gizlet-managed keys are written first so profiles cannot override them. */
    if (set_ini_key_at(sys_fd, "ppsspp.ini", "General", "CheckForNewVersion", "False", 0) != 0) goto out;
    if (set_ini_key_at(sys_fd, "ppsspp.ini", "General", "Language", lang, 0) != 0) goto out;
    if (set_ini_key_at(sys_fd, "ppsspp.ini", "General", "CurrentDirectory", browse, 0) != 0) goto out;
    if (set_ini_key_at(sys_fd, "ppsspp.ini", "Graphics", "FullScreen", "True", 0) != 0) goto out;
    if (set_ini_key_at(sys_fd, "ppsspp.ini", "SystemParam", "ButtonPreference", button_pref, 0) != 0) goto out;
    if (set_ini_key_at(sys_fd, "ppsspp.ini", "Control", "AnalogDeadzone", cfg.deadzone, 0) != 0) goto out;

    /* Apply board/SoC profile defaults (and one-time upstream-default migration per profile:revision). */
    char profile_name[160] = "";
    if (profiles_dir && profiles_dir[0]) {
        int prof_fd = safe_open_dir_root(profiles_dir);
        if (prof_fd < 0) {
            if (errno != ENOENT) {
                goto out;
            }
        } else {
            int matched = select_profile_at(prof_fd, compatible_buf, compatible_len,
                                            profile_name, sizeof(profile_name));
            int prc = 0;
            if (matched > 0) {
                prc = apply_profile_at(sys_fd, prof_fd, profile_name);
            }
            close(prof_fd);
            if (prc != 0) {
                goto out;
            }
            if (matched > 0 && selected_profile && selected_profile_sz > 0) {
                copy_str(selected_profile, selected_profile_sz, profile_name);
            }
        }
    }

    /* Guarantee baseline OpenGL + 1x defaults even if a profile omitted them. */
    if (set_ini_key_at(sys_fd, "ppsspp.ini", "Graphics", "GraphicsBackend", "0 (OPENGL)", 1) != 0) goto out;
    if (set_ini_key_at(sys_fd, "ppsspp.ini", "Graphics", "InternalResolution", "1", 1) != 0) goto out;

    rc = write_controls_ini_at(sys_fd, "controls.ini", &cfg);

out:
    close(sys_fd);
    return rc;
}

int ppsspp_apply_save_config(const char *save_dir, const char *browse_dir,
                             const char *gizlet_lang, const char *input_sh_text) {
    return ppsspp_apply_save_config_with_profiles(save_dir, browse_dir, gizlet_lang, input_sh_text,
                                                  NULL, NULL, 0, NULL, 0);
}
