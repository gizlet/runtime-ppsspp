#define _POSIX_C_SOURCE 200809L

#include "ppsspp_cfg.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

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
    {"guide", "10-4"},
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

static int mkdir_p(const char *path, mode_t mode) {
    char buf[1024];
    size_t len = strlen(path);
    if (len == 0 || len >= sizeof(buf)) {
        return -1;
    }
    memcpy(buf, path, len + 1);
    for (char *q = buf + 1; *q; q++) {
        if (*q == '/') {
            *q = '\0';
            if (mkdir(buf, mode) != 0 && errno != EEXIST) {
                return -1;
            }
            *q = '/';
        }
    }
    if (mkdir(buf, mode) != 0 && errno != EEXIST) {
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

int ppsspp_set_ini_key(const char *path, const char *section, const char *key,
                       const char *value, int only_if_missing) {
    FILE *in = fopen(path, "rb");
    char **lines = NULL;
    size_t n_lines = 0;
    size_t cap_lines = 0;
    int has_bom = 0;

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
                lines = realloc(lines, cap_lines * sizeof(char *));
            }
            lines[n_lines++] = strdup(buf);
            idx++;
        }
        fclose(in);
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
                        for (size_t k = 0; k < n_lines; k++) free(lines[k]);
                        free(lines);
                        return 0;
                    }
                    size_t needed = strlen(key) + strlen(value) + 8;
                    free(lines[i]);
                    lines[i] = malloc(needed);
                    snprintf(lines[i], needed, "%s = %s", key, value);
                    updated = 1;
                }
            }
        }
    }

    char tmp_path[1200];
    snprintf(tmp_path, sizeof(tmp_path), "%s.new", path);
    FILE *out = fopen(tmp_path, "wb");
    if (!out) {
        for (size_t k = 0; k < n_lines; k++) free(lines[k]);
        free(lines);
        return -1;
    }

    if (has_bom) {
        fwrite("\xEF\xBB\xBF", 1, 3, out);
    }

    for (size_t i = 0; i <= n_lines; i++) {
        if (!updated && found_sec && i == insert_at) {
            fprintf(out, "%s = %s\n", key, value);
            updated = 1;
        }
        if (i < n_lines) {
            fprintf(out, "%s\n", lines[i]);
        }
    }
    if (!found_sec) {
        if (n_lines > 0 && lines[n_lines - 1][0] != '\0') {
            fputc('\n', out);
        }
        fprintf(out, "[%s]\n%s = %s\n", section, key, value);
    }

    fclose(out);
    for (size_t k = 0; k < n_lines; k++) free(lines[k]);
    free(lines);

    if (rename(tmp_path, path) != 0) {
        remove(tmp_path);
        return -1;
    }
    return 0;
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

int ppsspp_write_controls_ini(const char *path, const struct ppsspp_input_cfg *cfg) {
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

    /* Pause: L2 + keyboard L2 + controller guide (10-4) + Escape (1-111 if unused). */
    mb_add_csv(&mbs[CTRL_IDX_PAUSE], &used, cfg->gamepad[GIZLET_BTN_L2], ppsspp_gamepad_code);
    mb_add_csv(&mbs[CTRL_IDX_PAUSE], &used, cfg->keyboard[GIZLET_KB_L2], ppsspp_keyboard_code);
    mb_add_code(&mbs[CTRL_IDX_PAUSE], &used, "10-4");
    if (!is_code_used(&used, "1-111")) {
        mb_add_code(&mbs[CTRL_IDX_PAUSE], &used, "1-111");
    }

    /* Fast-forward: R2 + keyboard R2 + Tab (1-61 if unused). */
    mb_add_csv(&mbs[CTRL_IDX_FF], &used, cfg->gamepad[GIZLET_BTN_R2], ppsspp_gamepad_code);
    mb_add_csv(&mbs[CTRL_IDX_FF], &used, cfg->keyboard[GIZLET_KB_R2], ppsspp_keyboard_code);
    if (!is_code_used(&used, "1-61")) {
        mb_add_code(&mbs[CTRL_IDX_FF], &used, "1-61");
    }

    FILE *in = fopen(path, "rb");
    char tmp_path[1200];
    snprintf(tmp_path, sizeof(tmp_path), "%s.new", path);
    FILE *out = fopen(tmp_path, "wb");
    if (!out) {
        if (in) fclose(in);
        return -1;
    }

    fwrite("\xEF\xBB\xBF", 1, 3, out);

    int emitted[CTRL_IDX_COUNT];
    memset(emitted, 0, sizeof(emitted));
    int in_sec = 0;
    int saw_sec = 0;

    if (in) {
        char buf[4096];
        size_t idx = 0;
        while (fgets(buf, sizeof(buf), in)) {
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
                            if (mbs[k].val[0]) fprintf(out, "%s = %s\n", k_ppsspp_ctrl_names[k], mbs[k].val);
                            else fprintf(out, "%s =\n", k_ppsspp_ctrl_names[k]);
                            emitted[k] = 1;
                        }
                    }
                }
                trimmed[strlen(trimmed) - 1] = '\0';
                in_sec = (strcmp(trimmed + 1, "ControlMapping") == 0);
                if (in_sec) saw_sec = 1;
                fprintf(out, "%s\n", buf);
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
                            if (mbs[m].val[0]) fprintf(out, "%s = %s\n", k_ppsspp_ctrl_names[m], mbs[m].val);
                            else fprintf(out, "%s =\n", k_ppsspp_ctrl_names[m]);
                            emitted[m] = 1;
                        }
                        continue;
                    }
                }
            }
            fprintf(out, "%s\n", buf);
        }
        fclose(in);
    }

    if (!saw_sec) {
        fprintf(out, "[ControlMapping]\n");
    }
    for (int k = 0; k < CTRL_IDX_COUNT; k++) {
        if (!emitted[k]) {
            if (mbs[k].val[0]) fprintf(out, "%s = %s\n", k_ppsspp_ctrl_names[k], mbs[k].val);
            else fprintf(out, "%s =\n", k_ppsspp_ctrl_names[k]);
        }
    }
    fclose(out);

    if (rename(tmp_path, path) != 0) {
        remove(tmp_path);
        return -1;
    }
    return 0;
}

int ppsspp_apply_save_config(const char *save_dir, const char *browse_dir,
                             const char *gizlet_lang, const char *input_sh_text) {
    char dir_buf[1200];
    snprintf(dir_buf, sizeof(dir_buf), "%s/PSP/SYSTEM", save_dir);
    if (mkdir_p(dir_buf, 0755) != 0) return -1;
    snprintf(dir_buf, sizeof(dir_buf), "%s/PSP/SAVEDATA", save_dir);
    if (mkdir_p(dir_buf, 0755) != 0) return -1;
    snprintf(dir_buf, sizeof(dir_buf), "%s/PSP/PPSSPP_STATE", save_dir);
    if (mkdir_p(dir_buf, 0755) != 0) return -1;

    struct ppsspp_input_cfg cfg;
    ppsspp_parse_input_sh(input_sh_text, &cfg);

    char ini_path[1200];
    char controls_path[1200];
    snprintf(ini_path, sizeof(ini_path), "%s/PSP/SYSTEM/ppsspp.ini", save_dir);
    snprintf(controls_path, sizeof(controls_path), "%s/PSP/SYSTEM/controls.ini", save_dir);

    const char *lang = ppsspp_lang_from_env(gizlet_lang);
    const char *button_pref = cfg.swap_ab ? "1" : "0";
    const char *browse = (browse_dir && browse_dir[0]) ? browse_dir : "/game/";

    if (ppsspp_set_ini_key(ini_path, "General", "CheckForNewVersion", "False", 0) != 0) return -1;
    if (ppsspp_set_ini_key(ini_path, "General", "Language", lang, 0) != 0) return -1;
    if (ppsspp_set_ini_key(ini_path, "General", "CurrentDirectory", browse, 0) != 0) return -1;
    if (ppsspp_set_ini_key(ini_path, "Graphics", "GraphicsBackend", "0 (OPENGL)", 1) != 0) return -1;
    if (ppsspp_set_ini_key(ini_path, "Graphics", "InternalResolution", "1", 1) != 0) return -1;
    if (ppsspp_set_ini_key(ini_path, "Graphics", "FullScreen", "True", 0) != 0) return -1;
    if (ppsspp_set_ini_key(ini_path, "SystemParam", "ButtonPreference", button_pref, 0) != 0) return -1;
    if (ppsspp_set_ini_key(ini_path, "Control", "AnalogDeadzone", cfg.deadzone, 0) != 0) return -1;

    return ppsspp_write_controls_ini(controls_path, &cfg);
}
