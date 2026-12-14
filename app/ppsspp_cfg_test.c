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

    /* Cleanup temp directory */
    char cmd[600];
    snprintf(cmd, sizeof(cmd), "rm -rf '%s'", dir);
    assert(system(cmd) == 0);

    printf("ppsspp_cfg_test: ALL PASSED\n");
    return 0;
}
