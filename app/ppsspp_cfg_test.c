#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE
#endif

#include "ppsspp_cfg.h"

#include <assert.h>
#include <dirent.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

static char *read_entire_file(const char *path) {
    FILE *f = fopen(path, "rb");
    assert(f != NULL);
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc((size_t)sz + 1);
    assert(buf != NULL);
    size_t n = fread(buf, 1, (size_t)sz, f);
    buf[n] = '\0';
    fclose(f);
    return buf;
}

static void assert_contains(const char *haystack, const char *needle) {
    if (!strstr(haystack, needle)) {
        fprintf(stderr, "Expected substring not found:\n  needle: %s\n  haystack:\n%s\n", needle, haystack);
        abort();
    }
}

int main(void) {
    /* 1. Language mapping */
    assert(strcmp(ppsspp_lang_from_env(NULL), "en_US") == 0);
    assert(strcmp(ppsspp_lang_from_env("en_US.UTF-8"), "en_US") == 0);
    assert(strcmp(ppsspp_lang_from_env("zh_CN"), "zh_CN") == 0);
    assert(strcmp(ppsspp_lang_from_env("zh-Hans"), "zh_CN") == 0);
    assert(strcmp(ppsspp_lang_from_env("zh_TW"), "zh_TW") == 0);
    assert(strcmp(ppsspp_lang_from_env("zh-Hant"), "zh_TW") == 0);
    assert(strcmp(ppsspp_lang_from_env("ja_JP"), "ja_JP") == 0);
    assert(strcmp(ppsspp_lang_from_env("ko_KR"), "ko_KR") == 0);

    /* 2. PPSSPP v2.0 SDL3 axis/button/keyboard codes */
    assert(strcmp(ppsspp_gamepad_code("left_trigger"), "10-4034") == 0);
    assert(strcmp(ppsspp_gamepad_code("right_trigger"), "10-4036") == 0);
    assert(ppsspp_gamepad_code("guide") == NULL);
    assert(strcmp(ppsspp_gamepad_code("east"), "10-190") == 0);
    assert(strcmp(ppsspp_gamepad_code("south"), "10-189") == 0);
    assert(strcmp(ppsspp_keyboard_code("ArrowUp"), "1-19") == 0);
    assert(strcmp(ppsspp_keyboard_code("Space"), "1-62") == 0);
    assert(strcmp(ppsspp_keyboard_code("Backspace"), "1-67") == 0);
    assert(strcmp(ppsspp_keyboard_code("Delete"), "1-112") == 0);
    assert(strcmp(ppsspp_keyboard_code("Escape"), "1-111") == 0);

    char tmpdir[] = "/tmp/ppsspp_cfg_test_XXXXXX";
    char *dir = mkdtemp(tmpdir);
    assert(dir != NULL);

    /* 3. Default Nintendo A/B layout (swap_ab = 0): Circle = east, Cross = south, ButtonPreference = 0 */
    const char *sh_default =
        "GIZLET_INPUT_VERSION=1\n"
        "GIZLET_SWAP_AB_RESOLVED=0\n"
        "GIZLET_GAMEPAD_UP=dpad_up\n"
        "GIZLET_GAMEPAD_DOWN=dpad_down\n"
        "GIZLET_GAMEPAD_LEFT=dpad_left\n"
        "GIZLET_GAMEPAD_RIGHT=dpad_right\n"
        "GIZLET_GAMEPAD_A=east\n"
        "GIZLET_GAMEPAD_B=south\n"
        "GIZLET_GAMEPAD_X=north\n"
        "GIZLET_GAMEPAD_Y=west\n"
        "GIZLET_GAMEPAD_L1=left_shoulder\n"
        "GIZLET_GAMEPAD_R1=right_shoulder\n"
        "GIZLET_GAMEPAD_L2=left_trigger\n"
        "GIZLET_GAMEPAD_R2=right_trigger\n"
        "GIZLET_GAMEPAD_SELECT=back\n"
        "GIZLET_GAMEPAD_START=start\n"
        "GIZLET_KEYBOARD_A=Space,KeyK\n"
        "GIZLET_KEYBOARD_B=Backspace,KeyJ\n"
        "GIZLET_DEADZONE_LEFT=0.25\n";

    assert(ppsspp_apply_save_config(dir, "/game/", "zh_CN", sh_default) == 0);

    char ini_path[512];
    char controls_path[512];
    snprintf(ini_path, sizeof(ini_path), "%s/PSP/SYSTEM/ppsspp.ini", dir);
    snprintf(controls_path, sizeof(controls_path), "%s/PSP/SYSTEM/controls.ini", dir);

    char *ini = read_entire_file(ini_path);
    assert_contains(ini, "Language = zh_CN");
    assert_contains(ini, "ButtonPreference = 0");
    assert_contains(ini, "AnalogDeadzone = 0.25");
    assert_contains(ini, "GraphicsBackend = 0 (OPENGL)");
    free(ini);

    char *ctrls = read_entire_file(controls_path);
    assert_contains(ctrls, "Circle = 10-190,1-62,1-39");
    assert_contains(ctrls, "Cross = 10-189,1-67,1-38");
    assert_contains(ctrls, "An.Up = 10-4003");
    assert_contains(ctrls, "RightAn.Up = 10-4029");
    assert_contains(ctrls, "Pause = 10-4034,1-54,1-111\n");
    assert_contains(ctrls, "Fast-forward = 10-4036,1-31,1-61");
    free(ctrls);

    /* A previous release bound Guide to Pause. Rebuild that entry on launch,
       even if a custom mapping still mentions Guide, without losing unrelated keys. */
    assert(ppsspp_set_ini_key(controls_path, "ControlMapping", "Pause", "10-4034,1-54,10-4,1-111", 0) == 0);
    assert(ppsspp_set_ini_key(controls_path, "ControlMapping", "Screenshot", "1-131", 0) == 0);
    const char *with_guide = "GIZLET_GAMEPAD_L2=left_trigger,guide\nGIZLET_KEYBOARD_L2=KeyZ\n";
    assert(ppsspp_apply_save_config(dir, "/game/", "zh_CN", with_guide) == 0);
    ctrls = read_entire_file(controls_path);
    assert_contains(ctrls, "Pause = 10-4034,1-54,1-111\n");
    assert(strstr(ctrls, ",10-4,") == NULL);
    assert_contains(ctrls, "Screenshot = 1-131\n");
    free(ctrls);

    /* 4. Swapped Xbox layout (swap_ab = 1): Cross = south (A), Circle = east (B), ButtonPreference = 1 */
    const char *sh_swapped =
        "GIZLET_INPUT_VERSION=1\n"
        "GIZLET_SWAP_AB_RESOLVED=1\n"
        "GIZLET_GAMEPAD_A=south\n"
        "GIZLET_GAMEPAD_B=east\n"
        "GIZLET_DEADZONE_LEFT=1.9\n"; /* Invalid deadzone -> clamped to 0.2 */

    /* Preserve custom INI sections/keys across updates */
    assert(ppsspp_set_ini_key(ini_path, "Graphics", "InternalResolution", "2", 0) == 0);
    assert(ppsspp_apply_save_config(dir, "/game/", "en_US", sh_swapped) == 0);

    ini = read_entire_file(ini_path);
    assert_contains(ini, "Language = en_US");
    assert_contains(ini, "ButtonPreference = 1");
    assert_contains(ini, "AnalogDeadzone = 0.2");
    assert_contains(ini, "InternalResolution = 2");
    free(ini);

    ctrls = read_entire_file(controls_path);
    assert_contains(ctrls, "Cross = 10-189,1-62,1-66,1-39");
    assert_contains(ctrls, "Circle = 10-190,1-67,1-38");
    free(ctrls);

    /* 5. Explicit empty/single overrides clear default bindings */
    const char *sh_custom =
        "GIZLET_INPUT_VERSION=1\n"
        "GIZLET_SWAP_AB_RESOLVED=0\n"
        "GIZLET_GAMEPAD_A=east\n"
        "GIZLET_GAMEPAD_B=south\n"
        "GIZLET_KEYBOARD_A=Space\n"
        "GIZLET_KEYBOARD_B=\n";
    assert(ppsspp_apply_save_config(dir, "/game/", "ja_JP", sh_custom) == 0);
    ini = read_entire_file(ini_path);
    assert_contains(ini, "Language = ja_JP");
    free(ini);
    ctrls = read_entire_file(controls_path);
    assert_contains(ctrls, "Circle = 10-190,1-62\n");
    assert_contains(ctrls, "Cross = 10-189\n");
    free(ctrls);

    /* 6. Symlink safety: ppsspp.ini.new, ppsspp.ini, controls.ini, and PSP/SYSTEM symlinks */
    char victim_file[512];
    snprintf(victim_file, sizeof(victim_file), "%s/victim.txt", dir);
    FILE *vf = fopen(victim_file, "wb");
    assert(vf != NULL);
    assert(fwrite("SAFE_SENTINEL", 1, 13, vf) == 13);
    assert(fclose(vf) == 0);

    char new_symlink[512];
    snprintf(new_symlink, sizeof(new_symlink), "%s/PSP/SYSTEM/ppsspp.ini.new", dir);
    assert(symlink(victim_file, new_symlink) == 0);
    assert(ppsspp_apply_save_config(dir, "/game/", "en_US", sh_custom) == 0);
    char *vcontent = read_entire_file(victim_file);
    assert(strcmp(vcontent, "SAFE_SENTINEL") == 0);
    free(vcontent);

    assert(unlink(ini_path) == 0);
    assert(symlink(victim_file, ini_path) == 0);
    assert(ppsspp_apply_save_config(dir, "/game/", "en_US", sh_custom) == -1);
    vcontent = read_entire_file(victim_file);
    assert(strcmp(vcontent, "SAFE_SENTINEL") == 0);
    free(vcontent);
    assert(unlink(ini_path) == 0);

    assert(ppsspp_apply_save_config(dir, "/game/", "en_US", sh_custom) == 0);
    assert(unlink(controls_path) == 0);
    assert(symlink(victim_file, controls_path) == 0);
    assert(ppsspp_apply_save_config(dir, "/game/", "en_US", sh_custom) == -1);
    vcontent = read_entire_file(victim_file);
    assert(strcmp(vcontent, "SAFE_SENTINEL") == 0);
    free(vcontent);
    assert(unlink(controls_path) == 0);

    /* Restore valid config files before testing write/close error preservation. */
    assert(ppsspp_apply_save_config(dir, "/game/", "ja_JP", sh_custom) == 0);

    /* 7. Preserve original INI files if fflush/fclose fails (e.g. disk full / EFBIG). */
    char *orig_ini = read_entire_file(ini_path);
    char *orig_ctrls = read_entire_file(controls_path);
    struct ppsspp_input_cfg parsed_cfg;
    ppsspp_parse_input_sh(sh_swapped, &parsed_cfg);

    pid_t pid = fork();
    assert(pid >= 0);
    if (pid == 0) {
        signal(SIGXFSZ, SIG_IGN);
        struct rlimit rl = {16, 16};
        assert(setrlimit(RLIMIT_FSIZE, &rl) == 0);
        assert(ppsspp_set_ini_key(ini_path, "General", "Language", "ko_KR", 0) == -1);
        assert(ppsspp_write_controls_ini(controls_path, &parsed_cfg) == -1);
        _exit(0);
    }
    int status = 0;
    assert(waitpid(pid, &status, 0) == pid);
    assert(WIFEXITED(status) && WEXITSTATUS(status) == 0);

    char *after_ini = read_entire_file(ini_path);
    char *after_ctrls = read_entire_file(controls_path);
    assert(strcmp(orig_ini, after_ini) == 0);
    assert(strcmp(orig_ctrls, after_ctrls) == 0);
    free(orig_ini);
    free(after_ini);
    free(orig_ctrls);
    free(after_ctrls);

    char sys_dir[512];
    snprintf(sys_dir, sizeof(sys_dir), "%s/PSP/SYSTEM", dir);
    DIR *sd = opendir(sys_dir);
    assert(sd != NULL);
    struct dirent *de;
    while ((de = readdir(sd)) != NULL) {
        assert(strstr(de->d_name, ".tmp.") == NULL);
    }
    closedir(sd);

    /* 8. Crafted symlink directory PSP/SYSTEM -> victim_dir must fail without writing into victim_dir. */
    char victim_dir[512];
    snprintf(victim_dir, sizeof(victim_dir), "%s/victim_dir", dir);
    assert(mkdir(victim_dir, 0755) == 0);
    char clear_cmd[600];
    snprintf(clear_cmd, sizeof(clear_cmd), "rm -rf '%s/PSP/SYSTEM'", dir);
    assert(system(clear_cmd) == 0);
    assert(symlink(victim_dir, sys_dir) == 0);
    assert(ppsspp_apply_save_config(dir, "/game/", "en_US", sh_custom) == -1);
    char victim_ini[560];
    snprintf(victim_ini, sizeof(victim_ini), "%s/ppsspp.ini", victim_dir);
    assert(access(victim_ini, F_OK) != 0);

    /* 9. Per-SoC/board default profile matching, fallback, symlink/traversal rejection, and user-edit preservation. */
    char prof_dir[512];
    snprintf(prof_dir, sizeof(prof_dir), "%s/profiles", dir);
    assert(mkdir(prof_dir, 0755) == 0);

    char pfile[600];
    snprintf(pfile, sizeof(pfile), "%s/default.ini", prof_dir);
    FILE *pf = fopen(pfile, "wb");
    assert(pf != NULL);
    fputs("# fallback profile\n[Graphics]\nGraphicsBackend = 0 (OPENGL)\nInternalResolution = 2\nFullScreen = False\n", pf);
    assert(fclose(pf) == 0);

    snprintf(pfile, sizeof(pfile), "%s/rockchip,rk3326.ini", prof_dir);
    pf = fopen(pfile, "wb");
    assert(pf != NULL);
    fputs("[GizletProfile]\nRevision = 1\n\n[Graphics]\nGraphicsBackend = 0 (OPENGL)\nInternalResolution = 1\nAnisotropyLevel = 0\nVerticalSync = False\nBloomHack = 2\nDepthRasterMode = 1\nFrameSkip = 1\nAutoFrameSkip = True\n", pf);
    assert(fclose(pf) == 0);

    snprintf(pfile, sizeof(pfile), "%s/gameconsole,r36s-v20.ini", prof_dir);
    pf = fopen(pfile, "wb");
    assert(pf != NULL);
    fputs("[Graphics]\nInternalResolution = 1\nBloomHack = 3\n", pf);
    assert(fclose(pf) == 0);

    /* Symlinked profile inside profiles_dir must be ignored (never followed). */
    snprintf(pfile, sizeof(pfile), "%s/bad,symlink.ini", prof_dir);
    assert(symlink(victim_file, pfile) == 0);

    char matched[160] = "";
    const char dt_r36s[] = "gameconsole,r36s-v20\0gameconsole,eeclone\0rockchip,rk3326\0";
    assert(ppsspp_select_profile(prof_dir, dt_r36s, sizeof(dt_r36s), matched, sizeof(matched)) == 1);
    assert(strcmp(matched, "gameconsole,r36s-v20.ini") == 0);

    const char dt_g80c[] = "gameconsole,g80c\0gameconsole,eeclone\0rockchip,rk3326\0";
    assert(ppsspp_select_profile(prof_dir, dt_g80c, sizeof(dt_g80c), matched, sizeof(matched)) == 1);
    assert(strcmp(matched, "rockchip,rk3326.ini") == 0);

    const char dt_traversal[] = "../escape\0/etc/passwd\0.hidden\0bad,symlink\0rockchip,rk3326\0";
    assert(ppsspp_select_profile(prof_dir, dt_traversal, sizeof(dt_traversal), matched, sizeof(matched)) == 1);
    assert(strcmp(matched, "rockchip,rk3326.ini") == 0);

    const char dt_unknown[] = "vendor,future-soc\0";
    assert(ppsspp_select_profile(prof_dir, dt_unknown, sizeof(dt_unknown), matched, sizeof(matched)) == 1);
    assert(strcmp(matched, "default.ini") == 0);

    assert(ppsspp_select_profile(prof_dir, NULL, 0, matched, sizeof(matched)) == 1);
    assert(strcmp(matched, "default.ini") == 0);

    /* Apply RK3326 profile into a fresh save dir, verify defaults seeded, stamp written & user edits preserved. */
    char save_rk[512];
    snprintf(save_rk, sizeof(save_rk), "%s/save_rk3326", dir);
    assert(mkdir(save_rk, 0755) == 0);
    assert(ppsspp_apply_save_config_with_profiles(save_rk, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == 0);
    assert(strcmp(matched, "rockchip,rk3326.ini") == 0);

    char rk_ini_path[600];
    char rk_stamp_path[600];
    snprintf(rk_ini_path, sizeof(rk_ini_path), "%s/PSP/SYSTEM/ppsspp.ini", save_rk);
    snprintf(rk_stamp_path, sizeof(rk_stamp_path), "%s/PSP/SYSTEM/.gizlet-profile", save_rk);
    char *rk_ini = read_entire_file(rk_ini_path);
    assert_contains(rk_ini, "AnisotropyLevel = 0\n");
    assert_contains(rk_ini, "VerticalSync = False\n");
    assert_contains(rk_ini, "BloomHack = 2\n");
    assert_contains(rk_ini, "DepthRasterMode = 1\n");
    assert_contains(rk_ini, "FrameSkip = 1\n");
    assert_contains(rk_ini, "AutoFrameSkip = True\n");
    assert_contains(rk_ini, "FullScreen = True\n");
    assert(strstr(rk_ini, "[GizletProfile]") == NULL);
    assert(strstr(rk_ini, "Revision") == NULL);
    free(rk_ini);

    char *rk_stamp = read_entire_file(rk_stamp_path);
    assert(strcmp(rk_stamp, "rockchip,rk3326.ini:1\n") == 0);
    free(rk_stamp);

    /* User edits FrameSkip = 0, AutoFrameSkip = False, VerticalSync = True -> preserved across relaunch. */
    assert(ppsspp_set_ini_key(rk_ini_path, "Graphics", "FrameSkip", "0", 0) == 0);
    assert(ppsspp_set_ini_key(rk_ini_path, "Graphics", "AutoFrameSkip", "False", 0) == 0);
    assert(ppsspp_set_ini_key(rk_ini_path, "Graphics", "VerticalSync", "True", 0) == 0);
    assert(ppsspp_apply_save_config_with_profiles(save_rk, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == 0);
    rk_ini = read_entire_file(rk_ini_path);
    assert_contains(rk_ini, "FrameSkip = 0\n");
    assert_contains(rk_ini, "AutoFrameSkip = False\n");
    assert_contains(rk_ini, "VerticalSync = True\n");
    assert_contains(rk_ini, "AnisotropyLevel = 0\n");
    free(rk_ini);

    /* Apply default.ini fallback -> FullScreen = True mandatory key must NOT be overwritten by profile's False. */
    char save_def[512];
    snprintf(save_def, sizeof(save_def), "%s/save_default", dir);
    assert(mkdir(save_def, 0755) == 0);
    assert(ppsspp_apply_save_config_with_profiles(save_def, "/game/", "en_US", sh_default,
                                                  prof_dir, dt_unknown, sizeof(dt_unknown),
                                                  matched, sizeof(matched)) == 0);
    assert(strcmp(matched, "default.ini") == 0);
    char def_ini_path[600];
    snprintf(def_ini_path, sizeof(def_ini_path), "%s/PSP/SYSTEM/ppsspp.ini", save_def);
    char *def_ini = read_entire_file(def_ini_path);
    assert_contains(def_ini, "InternalResolution = 2\n");
    assert_contains(def_ini, "FullScreen = True\n");
    assert(strstr(def_ini, "FullScreen = False") == NULL);
    free(def_ini);

    /* 10. One-time profile migration for existing v2.0.4 saves, user-edit preservation, revision bump & symlink defense. */
    /* 10a. Full untouched PPSSPP 2.0 upstream defaults (with UTF-8 BOM, no .gizlet-profile) -> all 5 keys migrate. */
    char save_v204[512];
    snprintf(save_v204, sizeof(save_v204), "%s/save_v204", dir);
    char v204_sys[600];
    char v204_ini_path[640];
    char v204_stamp_path[640];
    snprintf(v204_sys, sizeof(v204_sys), "%s/PSP", save_v204);
    assert(mkdir(save_v204, 0755) == 0);
    assert(mkdir(v204_sys, 0755) == 0);
    snprintf(v204_sys, sizeof(v204_sys), "%s/PSP/SYSTEM", save_v204);
    assert(mkdir(v204_sys, 0755) == 0);
    snprintf(v204_ini_path, sizeof(v204_ini_path), "%s/ppsspp.ini", v204_sys);
    snprintf(v204_stamp_path, sizeof(v204_stamp_path), "%s/.gizlet-profile", v204_sys);

    FILE *mf = fopen(v204_ini_path, "wb");
    assert(mf != NULL);
    fputs("\xEF\xBB\xBF[General]\nLanguage = zh_CN\n\n[CPU]\nCPUSpeed = 222\n\n[Graphics]\n"
          "GraphicsBackend = 0 (OPENGL)\nInternalResolution = 1\nAnisotropyLevel = 4\n"
          "VerticalSync = True\nBloomHack = 0\nDepthRasterMode = 0\nFrameSkip = 0\nAutoFrameSkip = False\n", mf);
    assert(fclose(mf) == 0);

    assert(ppsspp_apply_save_config_with_profiles(save_v204, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == 0);
    assert(strcmp(matched, "rockchip,rk3326.ini") == 0);

    char *v204_ini = read_entire_file(v204_ini_path);
    assert_contains(v204_ini, "AnisotropyLevel = 0\n");
    assert_contains(v204_ini, "VerticalSync = False\n");
    assert_contains(v204_ini, "BloomHack = 2\n");
    assert_contains(v204_ini, "DepthRasterMode = 1\n");
    assert_contains(v204_ini, "FrameSkip = 1\n");
    assert_contains(v204_ini, "AutoFrameSkip = True\n");
    assert_contains(v204_ini, "CPUSpeed = 222\n");
    assert(strstr(v204_ini, "[GizletProfile]") == NULL);
    free(v204_ini);

    char *v204_stamp = read_entire_file(v204_stamp_path);
    assert(strcmp(v204_stamp, "rockchip,rk3326.ini:1\n") == 0);
    free(v204_stamp);

    /* 10b. Idempotency: user reverts all migrated settings back to upstream defaults -> relaunch MUST NOT re-migrate. */
    assert(ppsspp_set_ini_key(v204_ini_path, "Graphics", "AnisotropyLevel", "4", 0) == 0);
    assert(ppsspp_set_ini_key(v204_ini_path, "Graphics", "VerticalSync", "True", 0) == 0);
    assert(ppsspp_set_ini_key(v204_ini_path, "Graphics", "BloomHack", "0", 0) == 0);
    assert(ppsspp_set_ini_key(v204_ini_path, "Graphics", "DepthRasterMode", "0", 0) == 0);
    assert(ppsspp_set_ini_key(v204_ini_path, "Graphics", "FrameSkip", "0", 0) == 0);
    assert(ppsspp_set_ini_key(v204_ini_path, "Graphics", "AutoFrameSkip", "False", 0) == 0);
    assert(ppsspp_apply_save_config_with_profiles(save_v204, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == 0);
    v204_ini = read_entire_file(v204_ini_path);
    assert_contains(v204_ini, "AnisotropyLevel = 4\n");
    assert_contains(v204_ini, "VerticalSync = True\n");
    assert_contains(v204_ini, "BloomHack = 0\n");
    assert_contains(v204_ini, "DepthRasterMode = 0\n");
    assert_contains(v204_ini, "FrameSkip = 0\n");
    assert_contains(v204_ini, "AutoFrameSkip = False\n");
    free(v204_ini);

    /* 10c. Partial user customization on v2.0.4 save: untouched keys migrate, customized keys & FrameSkip pair preserved. */
    char save_part[512];
    snprintf(save_part, sizeof(save_part), "%s/save_partial", dir);
    char part_sys[600];
    char part_ini_path[640];
    snprintf(part_sys, sizeof(part_sys), "%s/PSP", save_part);
    assert(mkdir(save_part, 0755) == 0);
    assert(mkdir(part_sys, 0755) == 0);
    snprintf(part_sys, sizeof(part_sys), "%s/PSP/SYSTEM", save_part);
    assert(mkdir(part_sys, 0755) == 0);
    snprintf(part_ini_path, sizeof(part_ini_path), "%s/ppsspp.ini", part_sys);

    mf = fopen(part_ini_path, "wb");
    assert(mf != NULL);
    fputs("[Graphics]\nGraphicsBackend = 0 (OPENGL)\nInternalResolution = 2\n"
          "AnisotropyLevel = 4\nVerticalSync = True\nBloomHack = 3\nDepthRasterMode = 2\n"
          "FrameSkip = 2\nAutoFrameSkip = False\n", mf);
    assert(fclose(mf) == 0);

    assert(ppsspp_apply_save_config_with_profiles(save_part, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == 0);
    char *part_ini = read_entire_file(part_ini_path);
    assert_contains(part_ini, "InternalResolution = 2\n");
    assert_contains(part_ini, "AnisotropyLevel = 0\n");
    assert_contains(part_ini, "VerticalSync = False\n");
    assert_contains(part_ini, "BloomHack = 3\n");
    assert_contains(part_ini, "DepthRasterMode = 2\n");
    assert_contains(part_ini, "FrameSkip = 2\n");
    assert_contains(part_ini, "AutoFrameSkip = False\n");
    free(part_ini);

    /* Reverse FrameSkip pair half: FrameSkip = 0 with AutoFrameSkip = True must preserve both. */
    char save_pair2[512];
    snprintf(save_pair2, sizeof(save_pair2), "%s/save_pair2", dir);
    char pair2_sys[600];
    char pair2_ini_path[640];
    snprintf(pair2_sys, sizeof(pair2_sys), "%s/PSP", save_pair2);
    assert(mkdir(save_pair2, 0755) == 0);
    assert(mkdir(pair2_sys, 0755) == 0);
    snprintf(pair2_sys, sizeof(pair2_sys), "%s/PSP/SYSTEM", save_pair2);
    assert(mkdir(pair2_sys, 0755) == 0);
    snprintf(pair2_ini_path, sizeof(pair2_ini_path), "%s/ppsspp.ini", pair2_sys);

    mf = fopen(pair2_ini_path, "wb");
    assert(mf != NULL);
    fputs("[Graphics]\nFrameSkip = 0\nAutoFrameSkip = True\nAnisotropyLevel = 4\n", mf);
    assert(fclose(mf) == 0);

    assert(ppsspp_apply_save_config_with_profiles(save_pair2, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == 0);
    char *pair2_ini = read_entire_file(pair2_ini_path);
    assert_contains(pair2_ini, "FrameSkip = 0\n");
    assert_contains(pair2_ini, "AutoFrameSkip = True\n");
    assert_contains(pair2_ini, "AnisotropyLevel = 0\n");
    free(pair2_ini);

    /* 10d. Revision 1 -> 2 upgrade: ONLY newly introduced rev-2 key (DepthRasterMode)
       migrates; all rev-1 keys that the user previously reverted back to upstream defaults
       in 10b MUST remain preserved while .gizlet-profile updates to revision 2. */
    snprintf(pfile, sizeof(pfile), "%s/rockchip,rk3326.ini", prof_dir);
    pf = fopen(pfile, "wb");
    assert(pf != NULL);
    fputs("[GizletProfile]\nRevision = 2\n\n[Graphics]\nGraphicsBackend = 0 (OPENGL)\nInternalResolution = 1\nAnisotropyLevel = 0\nVerticalSync = False\nBloomHack = 2\nDepthRasterMode = 1\nFrameSkip = 1\nAutoFrameSkip = True\n", pf);
    assert(fclose(pf) == 0);

    assert(ppsspp_apply_save_config_with_profiles(save_v204, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == 0);
    v204_ini = read_entire_file(v204_ini_path);
    assert_contains(v204_ini, "AnisotropyLevel = 4\n");
    assert_contains(v204_ini, "VerticalSync = True\n");
    assert_contains(v204_ini, "BloomHack = 0\n");
    assert_contains(v204_ini, "DepthRasterMode = 1\n");
    assert_contains(v204_ini, "FrameSkip = 0\n");
    assert_contains(v204_ini, "AutoFrameSkip = False\n");
    free(v204_ini);
    v204_stamp = read_entire_file(v204_stamp_path);
    assert(strcmp(v204_stamp, "rockchip,rk3326.ini:2\n") == 0);
    free(v204_stamp);

    /* 10d2. Revision 1 -> 2 upgrade where user already customized DepthRasterMode = 2 (Off):
       neither DepthRasterMode nor any rev-1 user choices are overwritten. */
    char save_rev1_custom[512];
    snprintf(save_rev1_custom, sizeof(save_rev1_custom), "%s/save_rev1_custom", dir);
    char rev1_sys[600];
    char rev1_ini_path[640];
    char rev1_stamp_path[640];
    snprintf(rev1_sys, sizeof(rev1_sys), "%s/PSP", save_rev1_custom);
    assert(mkdir(save_rev1_custom, 0755) == 0);
    assert(mkdir(rev1_sys, 0755) == 0);
    snprintf(rev1_sys, sizeof(rev1_sys), "%s/PSP/SYSTEM", save_rev1_custom);
    assert(mkdir(rev1_sys, 0755) == 0);
    snprintf(rev1_ini_path, sizeof(rev1_ini_path), "%s/ppsspp.ini", rev1_sys);
    snprintf(rev1_stamp_path, sizeof(rev1_stamp_path), "%s/.gizlet-profile", rev1_sys);

    mf = fopen(rev1_ini_path, "wb");
    assert(mf != NULL);
    fputs("[Graphics]\nGraphicsBackend = 0 (OPENGL)\nInternalResolution = 1\n"
          "AnisotropyLevel = 4\nVerticalSync = True\nBloomHack = 0\n"
          "DepthRasterMode = 2\nFrameSkip = 0\nAutoFrameSkip = False\n", mf);
    assert(fclose(mf) == 0);
    mf = fopen(rev1_stamp_path, "wb");
    assert(mf != NULL);
    fputs("rockchip,rk3326.ini:1\n", mf);
    assert(fclose(mf) == 0);

    assert(ppsspp_apply_save_config_with_profiles(save_rev1_custom, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == 0);
    char *rev1_ini = read_entire_file(rev1_ini_path);
    assert_contains(rev1_ini, "AnisotropyLevel = 4\n");
    assert_contains(rev1_ini, "VerticalSync = True\n");
    assert_contains(rev1_ini, "BloomHack = 0\n");
    assert_contains(rev1_ini, "DepthRasterMode = 2\n");
    assert_contains(rev1_ini, "FrameSkip = 0\n");
    assert_contains(rev1_ini, "AutoFrameSkip = False\n");
    free(rev1_ini);
    char *rev1_stamp = read_entire_file(rev1_stamp_path);
    assert(strcmp(rev1_stamp, "rockchip,rk3326.ini:2\n") == 0);
    free(rev1_stamp);

    /* 10e. Malformed [GizletProfile] revision (containing ':') or unknown metadata key is rejected. */
    snprintf(pfile, sizeof(pfile), "%s/bad,rev.ini", prof_dir);
    pf = fopen(pfile, "wb");
    assert(pf != NULL);
    fputs("[GizletProfile]\nRevision = 1:bad\n\n[Graphics]\nBloomHack = 2\n", pf);
    assert(fclose(pf) == 0);
    const char dt_badrev[] = "bad,rev\0";
    assert(ppsspp_apply_save_config_with_profiles(save_v204, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_badrev, sizeof(dt_badrev),
                                                  matched, sizeof(matched)) == -1);

    /* 10f. Symlinked .gizlet-profile -> victim_file must fail cleanly without touching victim_file. */
    assert(unlink(v204_stamp_path) == 0);
    assert(symlink(victim_file, v204_stamp_path) == 0);
    assert(ppsspp_apply_save_config_with_profiles(save_v204, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_g80c, sizeof(dt_g80c),
                                                  matched, sizeof(matched)) == -1);
    vcontent = read_entire_file(victim_file);
    assert(strcmp(vcontent, "SAFE_SENTINEL") == 0);
    free(vcontent);

    /* 10g. H700 DT compatible matches allwinner,sun50i-h700.ini and migrates untouched defaults. */
    snprintf(pfile, sizeof(pfile), "%s/allwinner,sun50i-h700.ini", prof_dir);
    pf = fopen(pfile, "wb");
    assert(pf != NULL);
    fputs("[GizletProfile]\nRevision = 2\n\n[Graphics]\nGraphicsBackend = 0 (OPENGL)\n"
          "InternalResolution = 1\nAnisotropyLevel = 0\nVerticalSync = False\n"
          "BloomHack = 2\nDepthRasterMode = 1\nFrameSkip = 1\nAutoFrameSkip = True\n", pf);
    assert(fclose(pf) == 0);
    char save_h700[512];
    snprintf(save_h700, sizeof(save_h700), "%s/save_h700", dir);
    assert(mkdir(save_h700, 0755) == 0);
    const char dt_h700[] = "anbernic,rg35xx-pro\0allwinner,sun50i-h700\0";
    assert(ppsspp_apply_save_config_with_profiles(save_h700, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_h700, sizeof(dt_h700),
                                                  matched, sizeof(matched)) == 0);
    assert(strcmp(matched, "allwinner,sun50i-h700.ini") == 0);
    char h700_ini_path[640];
    snprintf(h700_ini_path, sizeof(h700_ini_path), "%s/PSP/SYSTEM/ppsspp.ini", save_h700);
    char *h700_ini = read_entire_file(h700_ini_path);
    assert_contains(h700_ini, "GraphicsBackend = 0 (OPENGL)\n");
    assert_contains(h700_ini, "DepthRasterMode = 1\n");
    assert_contains(h700_ini, "FrameSkip = 1\n");
    assert_contains(h700_ini, "AutoFrameSkip = True\n");
    free(h700_ini);

    /* 10h. RK3566 DT compatible matches rockchip,rk3566.ini, migrates default.ini:1 saves
       losslessly, preserves user edits & FrameSkip pair, and keeps post-migration reverts. */
    snprintf(pfile, sizeof(pfile), "%s/rockchip,rk3566.ini", prof_dir);
    pf = fopen(pfile, "wb");
    assert(pf != NULL);
    fputs("[GizletProfile]\nRevision = 2\n\n[Graphics]\nGraphicsBackend = 0 (OPENGL)\n"
          "InternalResolution = 1\nAnisotropyLevel = 0\nVerticalSync = False\n"
          "BloomHack = 2\nDepthRasterMode = 1\nFrameSkip = 1\nAutoFrameSkip = True\n", pf);
    assert(fclose(pf) == 0);

    const char dt_rk3566[] = "anbernic,rg353v\0rockchip,rk3566\0";
    char save_rk3566_fresh[512];
    snprintf(save_rk3566_fresh, sizeof(save_rk3566_fresh), "%s/save_rk3566_fresh", dir);
    assert(mkdir(save_rk3566_fresh, 0755) == 0);
    assert(ppsspp_apply_save_config_with_profiles(save_rk3566_fresh, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_rk3566, sizeof(dt_rk3566),
                                                  matched, sizeof(matched)) == 0);
    assert(strcmp(matched, "rockchip,rk3566.ini") == 0);
    char rk3566_ini_path[640];
    char rk3566_stamp_path[640];
    snprintf(rk3566_ini_path, sizeof(rk3566_ini_path), "%s/PSP/SYSTEM/ppsspp.ini", save_rk3566_fresh);
    snprintf(rk3566_stamp_path, sizeof(rk3566_stamp_path), "%s/PSP/SYSTEM/.gizlet-profile", save_rk3566_fresh);
    char *rk3566_ini = read_entire_file(rk3566_ini_path);
    assert_contains(rk3566_ini, "GraphicsBackend = 0 (OPENGL)\n");
    assert_contains(rk3566_ini, "InternalResolution = 1\n");
    assert_contains(rk3566_ini, "AnisotropyLevel = 0\n");
    assert_contains(rk3566_ini, "VerticalSync = False\n");
    assert_contains(rk3566_ini, "BloomHack = 2\n");
    assert_contains(rk3566_ini, "DepthRasterMode = 1\n");
    assert_contains(rk3566_ini, "FrameSkip = 1\n");
    assert_contains(rk3566_ini, "AutoFrameSkip = True\n");
    free(rk3566_ini);
    char *rk3566_stamp = read_entire_file(rk3566_stamp_path);
    assert(strcmp(rk3566_stamp, "rockchip,rk3566.ini:2\n") == 0);
    free(rk3566_stamp);

    /* Existing RK3566 save previously stamped default.ini:1 with all 6 untouched defaults. */
    char save_rk3566_mig[512];
    snprintf(save_rk3566_mig, sizeof(save_rk3566_mig), "%s/save_rk3566_mig", dir);
    char rk3566_mig_sys[600];
    snprintf(rk3566_mig_sys, sizeof(rk3566_mig_sys), "%s/PSP", save_rk3566_mig);
    assert(mkdir(save_rk3566_mig, 0755) == 0);
    assert(mkdir(rk3566_mig_sys, 0755) == 0);
    snprintf(rk3566_mig_sys, sizeof(rk3566_mig_sys), "%s/PSP/SYSTEM", save_rk3566_mig);
    assert(mkdir(rk3566_mig_sys, 0755) == 0);
    snprintf(rk3566_ini_path, sizeof(rk3566_ini_path), "%s/ppsspp.ini", rk3566_mig_sys);
    snprintf(rk3566_stamp_path, sizeof(rk3566_stamp_path), "%s/.gizlet-profile", rk3566_mig_sys);
    mf = fopen(rk3566_ini_path, "wb");
    assert(mf != NULL);
    fputs("[Graphics]\nGraphicsBackend = 0 (OPENGL)\nInternalResolution = 1\n"
          "AnisotropyLevel = 4\nVerticalSync = True\nBloomHack = 0\n"
          "DepthRasterMode = 0\nFrameSkip = 0\nAutoFrameSkip = False\n", mf);
    assert(fclose(mf) == 0);
    mf = fopen(rk3566_stamp_path, "wb");
    assert(mf != NULL);
    fputs("default.ini:1\n", mf);
    assert(fclose(mf) == 0);

    assert(ppsspp_apply_save_config_with_profiles(save_rk3566_mig, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_rk3566, sizeof(dt_rk3566),
                                                  matched, sizeof(matched)) == 0);
    assert(strcmp(matched, "rockchip,rk3566.ini") == 0);
    rk3566_ini = read_entire_file(rk3566_ini_path);
    assert_contains(rk3566_ini, "AnisotropyLevel = 0\n");
    assert_contains(rk3566_ini, "VerticalSync = False\n");
    assert_contains(rk3566_ini, "BloomHack = 2\n");
    assert_contains(rk3566_ini, "DepthRasterMode = 1\n");
    assert_contains(rk3566_ini, "FrameSkip = 1\n");
    assert_contains(rk3566_ini, "AutoFrameSkip = True\n");
    free(rk3566_ini);
    rk3566_stamp = read_entire_file(rk3566_stamp_path);
    assert(strcmp(rk3566_stamp, "rockchip,rk3566.ini:2\n") == 0);
    free(rk3566_stamp);

    /* User reverts VerticalSync & FrameSkip after migration -> must stick across relaunch. */
    assert(ppsspp_set_ini_key(rk3566_ini_path, "Graphics", "VerticalSync", "True", 0) == 0);
    assert(ppsspp_set_ini_key(rk3566_ini_path, "Graphics", "FrameSkip", "0", 0) == 0);
    assert(ppsspp_apply_save_config_with_profiles(save_rk3566_mig, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_rk3566, sizeof(dt_rk3566),
                                                  matched, sizeof(matched)) == 0);
    rk3566_ini = read_entire_file(rk3566_ini_path);
    assert_contains(rk3566_ini, "VerticalSync = True\n");
    assert_contains(rk3566_ini, "FrameSkip = 0\n");
    free(rk3566_ini);

    /* Existing default.ini:1 RK3566 save with partial user customizations -> preserve custom keys. */
    char save_rk3566_part[512];
    snprintf(save_rk3566_part, sizeof(save_rk3566_part), "%s/save_rk3566_part", dir);
    snprintf(rk3566_mig_sys, sizeof(rk3566_mig_sys), "%s/PSP", save_rk3566_part);
    assert(mkdir(save_rk3566_part, 0755) == 0);
    assert(mkdir(rk3566_mig_sys, 0755) == 0);
    snprintf(rk3566_mig_sys, sizeof(rk3566_mig_sys), "%s/PSP/SYSTEM", save_rk3566_part);
    assert(mkdir(rk3566_mig_sys, 0755) == 0);
    snprintf(rk3566_ini_path, sizeof(rk3566_ini_path), "%s/ppsspp.ini", rk3566_mig_sys);
    snprintf(rk3566_stamp_path, sizeof(rk3566_stamp_path), "%s/.gizlet-profile", rk3566_mig_sys);
    mf = fopen(rk3566_ini_path, "wb");
    assert(mf != NULL);
    fputs("[Graphics]\nGraphicsBackend = 3 (VULKAN)\nInternalResolution = 2\n"
          "AnisotropyLevel = 4\nVerticalSync = True\nBloomHack = 3\n"
          "DepthRasterMode = 0\nFrameSkip = 2\nAutoFrameSkip = False\n", mf);
    assert(fclose(mf) == 0);
    mf = fopen(rk3566_stamp_path, "wb");
    assert(mf != NULL);
    fputs("default.ini:1\n", mf);
    assert(fclose(mf) == 0);

    assert(ppsspp_apply_save_config_with_profiles(save_rk3566_part, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_rk3566, sizeof(dt_rk3566),
                                                  matched, sizeof(matched)) == 0);
    rk3566_ini = read_entire_file(rk3566_ini_path);
    assert_contains(rk3566_ini, "GraphicsBackend = 3 (VULKAN)\n");
    assert_contains(rk3566_ini, "InternalResolution = 2\n");
    assert_contains(rk3566_ini, "AnisotropyLevel = 0\n");
    assert_contains(rk3566_ini, "VerticalSync = False\n");
    assert_contains(rk3566_ini, "BloomHack = 3\n");
    assert_contains(rk3566_ini, "DepthRasterMode = 1\n");
    assert_contains(rk3566_ini, "FrameSkip = 2\n");
    assert_contains(rk3566_ini, "AutoFrameSkip = False\n");
    free(rk3566_ini);
    rk3566_stamp = read_entire_file(rk3566_stamp_path);
    assert(strcmp(rk3566_stamp, "rockchip,rk3566.ini:2\n") == 0);
    free(rk3566_stamp);

    /* 10i. Allwinner A133 DT compatible matches allwinner,sun50i-a133.ini and migrates default.ini:1. */
    snprintf(pfile, sizeof(pfile), "%s/allwinner,sun50i-a133.ini", prof_dir);
    pf = fopen(pfile, "wb");
    assert(pf != NULL);
    fputs("[GizletProfile]\nRevision = 2\n\n[Graphics]\nGraphicsBackend = 0 (OPENGL)\n"
          "InternalResolution = 1\nAnisotropyLevel = 0\nVerticalSync = False\n"
          "BloomHack = 2\nDepthRasterMode = 1\nFrameSkip = 1\nAutoFrameSkip = True\n", pf);
    assert(fclose(pf) == 0);

    const char dt_a133[] = "trimui,brick-pro\0allwinner,sun50i-a133\0allwinner,sun50i-a100\0";
    char save_a133[512];
    snprintf(save_a133, sizeof(save_a133), "%s/save_a133", dir);
    char a133_sys[600];
    snprintf(a133_sys, sizeof(a133_sys), "%s/PSP", save_a133);
    assert(mkdir(save_a133, 0755) == 0);
    assert(mkdir(a133_sys, 0755) == 0);
    snprintf(a133_sys, sizeof(a133_sys), "%s/PSP/SYSTEM", save_a133);
    assert(mkdir(a133_sys, 0755) == 0);
    char a133_ini_path[640];
    char a133_stamp_path[640];
    snprintf(a133_ini_path, sizeof(a133_ini_path), "%s/ppsspp.ini", a133_sys);
    snprintf(a133_stamp_path, sizeof(a133_stamp_path), "%s/.gizlet-profile", a133_sys);
    mf = fopen(a133_ini_path, "wb");
    assert(mf != NULL);
    fputs("[Graphics]\nGraphicsBackend = 0 (OPENGL)\nInternalResolution = 1\n"
          "AnisotropyLevel = 4\nVerticalSync = True\nBloomHack = 0\n"
          "DepthRasterMode = 0\nFrameSkip = 0\nAutoFrameSkip = False\n", mf);
    assert(fclose(mf) == 0);
    mf = fopen(a133_stamp_path, "wb");
    assert(mf != NULL);
    fputs("default.ini:1\n", mf);
    assert(fclose(mf) == 0);

    assert(ppsspp_apply_save_config_with_profiles(save_a133, "/game/", "zh_CN", sh_default,
                                                  prof_dir, dt_a133, sizeof(dt_a133),
                                                  matched, sizeof(matched)) == 0);
    assert(strcmp(matched, "allwinner,sun50i-a133.ini") == 0);
    char *a133_ini = read_entire_file(a133_ini_path);
    assert_contains(a133_ini, "GraphicsBackend = 0 (OPENGL)\n");
    assert_contains(a133_ini, "AnisotropyLevel = 0\n");
    assert_contains(a133_ini, "VerticalSync = False\n");
    assert_contains(a133_ini, "BloomHack = 2\n");
    assert_contains(a133_ini, "DepthRasterMode = 1\n");
    assert_contains(a133_ini, "FrameSkip = 1\n");
    assert_contains(a133_ini, "AutoFrameSkip = True\n");
    free(a133_ini);
    char *a133_stamp = read_entire_file(a133_stamp_path);
    assert(strcmp(a133_stamp, "allwinner,sun50i-a133.ini:2\n") == 0);
    free(a133_stamp);

    /* Cleanup temp directory */
    char cmd[600];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    assert(system(cmd) == 0);

    printf("ppsspp_cfg_test: ALL PASSED\n");
    return 0;
}
