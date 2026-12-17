#ifndef PPSSPP_CFG_H
#define PPSSPP_CFG_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PPSSPP_CFG_MAX_STR 512
#define PPSSPP_CFG_MAX_DEADZONE 32
#define PPSSPP_PROFILES_DIR "/usr/share/gizlet-ppsspp/profiles"

enum {
    GIZLET_BTN_UP = 0,
    GIZLET_BTN_DOWN,
    GIZLET_BTN_LEFT,
    GIZLET_BTN_RIGHT,
    GIZLET_BTN_A,
    GIZLET_BTN_B,
    GIZLET_BTN_X,
    GIZLET_BTN_Y,
    GIZLET_BTN_L1,
    GIZLET_BTN_R1,
    GIZLET_BTN_L2,
    GIZLET_BTN_R2,
    GIZLET_BTN_SELECT,
    GIZLET_BTN_START,
    GIZLET_BTN_L3,
    GIZLET_BTN_R3,
    GIZLET_BTN_COUNT
};

enum {
    GIZLET_KB_UP = 0,
    GIZLET_KB_DOWN,
    GIZLET_KB_LEFT,
    GIZLET_KB_RIGHT,
    GIZLET_KB_A,
    GIZLET_KB_B,
    GIZLET_KB_X,
    GIZLET_KB_Y,
    GIZLET_KB_L1,
    GIZLET_KB_R1,
    GIZLET_KB_L2,
    GIZLET_KB_R2,
    GIZLET_KB_SELECT,
    GIZLET_KB_START,
    GIZLET_KB_L3,
    GIZLET_KB_R3,
    GIZLET_KB_LSTICK_UP,
    GIZLET_KB_LSTICK_DOWN,
    GIZLET_KB_LSTICK_LEFT,
    GIZLET_KB_LSTICK_RIGHT,
    GIZLET_KB_RSTICK_UP,
    GIZLET_KB_RSTICK_DOWN,
    GIZLET_KB_RSTICK_LEFT,
    GIZLET_KB_RSTICK_RIGHT,
    GIZLET_KB_COUNT
};

struct ppsspp_input_cfg {
    int swap_ab;
    char deadzone[PPSSPP_CFG_MAX_DEADZONE];
    char gamepad[GIZLET_BTN_COUNT][PPSSPP_CFG_MAX_STR];
    char keyboard[GIZLET_KB_COUNT][PPSSPP_CFG_MAX_STR];
};

const char *ppsspp_lang_from_env(const char *gizlet_lang);

void ppsspp_parse_input_sh(const char *sh_text, struct ppsspp_input_cfg *out);

const char *ppsspp_gamepad_code(const char *pos);
const char *ppsspp_keyboard_code(const char *w3c_code);

int ppsspp_set_ini_key(const char *path, const char *section, const char *key,
                       const char *value, int only_if_missing);

int ppsspp_write_controls_ini(const char *path, const struct ppsspp_input_cfg *cfg);

int ppsspp_select_profile(const char *profiles_dir,
                          const char *compatible_buf, size_t compatible_len,
                          char *out_name, size_t out_sz);

int ppsspp_apply_save_config_with_profiles(const char *save_dir,
                                           const char *browse_dir,
                                           const char *gizlet_lang,
                                           const char *input_sh_text,
                                           const char *profiles_dir,
                                           const char *compatible_buf,
                                           size_t compatible_len,
                                           char *selected_profile,
                                           size_t selected_profile_sz);

int ppsspp_apply_save_config(const char *save_dir, const char *browse_dir,
                             const char *gizlet_lang, const char *input_sh_text);

#ifdef __cplusplus
}
#endif

#endif
