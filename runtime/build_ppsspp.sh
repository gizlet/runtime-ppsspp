#!/bin/sh
# Builds PPSSPP 2.0 (PPSSPPSDL + PPSSPPHeadless) inside the pinned Debian forky
# sysroot against our slim SDL3 + static SDL3_ttf.
set -eu

sdl_bin_out=$1
headless_bin_out=$2
assets_tar_out=$3
tests_tar_out=$4
copyright_out=$5

work=/tmp/ppsspp-work
sdl_stage=/tmp/sdl3-stage
rm -rf "$work" "$sdl_stage"
mkdir -p "$work" "$sdl_stage"

tar -xf /in/sdl3-install.tar -C "$sdl_stage"
tar -xf /in/ppsspp.tar.xz -C "$work"

src=$(find "$work" -mindepth 1 -maxdepth 1 -type d -name 'ppsspp-*' | head -n 1)
[ -n "$src" ] || { echo "missing PPSSPP source dir" >&2; exit 1; }

if [ -d /in/patches ]; then
    for p in /in/patches/*.patch; do
        [ -f "$p" ] || continue
        patch -d "$src" -p1 < "$p"
    done
fi

# Note: CMake passes FindSDL3/FindSDL3_ttf via CMAKE_PREFIX_PATH inside $sdl_stage/usr.
# PKG_CONFIG_PATH lets CMake find sdl3.pc / sdl3-ttf.pc if needed.
export PKG_CONFIG_PATH="$sdl_stage/usr/lib/aarch64-linux-gnu/pkgconfig"

#PPSSPP uses OpenGL ES 2/3 through SDL3's KMSDRM context (USING_EGL=OFF so
#SDLGLGraphicsContext lets SDL3 create the native KMSDRM/GBM/EGL surface) and
#Vulkan direct-to-display via VK_KHR_display / VK_EXT_acquire_drm_display.
GCC_AR=$(command -v gcc-ar)
GCC_RANLIB=$(command -v gcc-ranlib)
GCC_NM=$(command -v gcc-nm)
OPT_FLAGS="-march=armv8-a -mtune=cortex-a35 -O3 -flto=auto -fno-semantic-interposition -fomit-frame-pointer -ffunction-sections -fdata-sections"

cmake -S "$src" -B "$work/build" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/usr \
    -DCMAKE_INSTALL_DATADIR=lib \
    -DCMAKE_AR="$GCC_AR" \
    -DCMAKE_RANLIB="$GCC_RANLIB" \
    -DCMAKE_NM="$GCC_NM" \
    -DCMAKE_PREFIX_PATH="$sdl_stage/usr" \
    -DCMAKE_INCLUDE_PATH="$sdl_stage/usr/include" \
    -DCMAKE_LIBRARY_PATH="$sdl_stage/usr/lib/aarch64-linux-gnu" \
    -DCMAKE_DISABLE_FIND_PACKAGE_X11=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Wayland=TRUE \
    -DCMAKE_DISABLE_FIND_PACKAGE_Fontconfig=TRUE \
    -DCMAKE_C_FLAGS="$OPT_FLAGS" \
    -DCMAKE_CXX_FLAGS="$OPT_FLAGS" \
    -DCMAKE_EXE_LINKER_FLAGS="-flto=auto -Wl,-O1,--gc-sections,-rpath-link,$sdl_stage/usr/lib/aarch64-linux-gnu" \
    -DOPENGL_LIBRARIES="-Wl,--push-state,--no-as-needed,-lGLESv2,-lEGL,--pop-state" \
    -DUSING_GLES2=ON \
    -DUSING_EGL=OFF \
    -DPPSSPP_NO_X11=ON \
    -DUSING_X11_VULKAN=OFF \
    -DUSE_WAYLAND_WSI=OFF \
    -DUSE_VULKAN_DISPLAY_KHR=ON \
    -DHEADLESS=ON \
    -DUSE_FFMPEG=ON \
    -DUSE_SYSTEM_FFMPEG=OFF \
    -DUSE_DISCORD=OFF \
    -DUSE_MINIUPNPC=ON \
    -DUSE_SYSTEM_MINIUPNPC=OFF \
    -DUSE_SYSTEM_SNAPPY=OFF \
    -DUSE_SYSTEM_LIBZIP=OFF \
    -DUSE_SYSTEM_LIBCHDR=OFF \
    -DUSE_SYSTEM_LIBPNG=ON \
    -DUSE_SYSTEM_ZSTD=ON \
    -DUNITTEST=OFF

cmake --build "$work/build" --target PPSSPPSDL PPSSPPHeadless

# Unit-test patched SDL/SDLUtil.cpp (KMSDRM Vulkan window-system detection and Linux
# desktop-session gating) plus portable-file-dialogs.h (_exit(1) after fork() in a
# multi-threaded process).
mkdir -p "$work/sdlutil-test/SDL3"
cat <<'EOF' > "$work/sdlutil-test/SDL3/SDL.h"
#pragma once
#include <cstdint>
#include <cstring>
using Sint64 = int64_t;
using SDL_PropertiesID = uint32_t;
struct SDL_Window { int dummy; };
#define SDL_PROP_WINDOW_X11_DISPLAY_POINTER "x11.display"
#define SDL_PROP_WINDOW_X11_WINDOW_NUMBER "x11.window"
#define SDL_PROP_WINDOW_WAYLAND_DISPLAY_POINTER "wayland.display"
#define SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER "wayland.surface"
#define SDL_PROP_WINDOW_KMSDRM_DEVICE_INDEX_NUMBER "kmsdrm.devindex"
#define SDL_PROP_WINDOW_KMSDRM_DRM_FD_NUMBER "kmsdrm.drmfd"
inline int SDL_strcmp(const char *a, const char *b) { return std::strcmp(a, b); }
SDL_PropertiesID SDL_GetWindowProperties(SDL_Window *w);
void *SDL_GetPointerProperty(SDL_PropertiesID props, const char *name, void *def);
Sint64 SDL_GetNumberProperty(SDL_PropertiesID props, const char *name, Sint64 def);
const char *SDL_GetCurrentVideoDriver(void);
EOF
cat <<'EOF' > "$work/sdlutil-test/test_sdlutil.cpp"
#include <atomic>
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <thread>
#include <unistd.h>
#include <SDL3/SDL.h>
#include "Common/GPU/GraphicsContext.h"
#include "SDL/SDLUtil.h"
#include "ext/portable-file-dialogs/portable-file-dialogs.h"

static const char *g_driver = nullptr;
static Sint64 g_dev_idx = -1;
static Sint64 g_drm_fd = -1;
SDL_PropertiesID SDL_GetWindowProperties(SDL_Window *) { return 1; }
void *SDL_GetPointerProperty(SDL_PropertiesID, const char *, void *def) { return def; }
Sint64 SDL_GetNumberProperty(SDL_PropertiesID, const char *name, Sint64 def) {
    if (std::strcmp(name, SDL_PROP_WINDOW_KMSDRM_DEVICE_INDEX_NUMBER) == 0 && g_dev_idx >= 0) return g_dev_idx;
    if (std::strcmp(name, SDL_PROP_WINDOW_KMSDRM_DRM_FD_NUMBER) == 0 && g_drm_fd >= 0) return g_drm_fd;
    return def;
}
const char *SDL_GetCurrentVideoDriver(void) { return g_driver; }

static std::mutex g_atexitMutex;
static std::atomic<bool> g_lockHeld{false};
static std::atomic<bool> g_releaseLock{false};
static bool g_armAtExit = false;

static void ChildAtExitMustNotRun() {
    if (g_armAtExit) {
        std::lock_guard<std::mutex> lock(g_atexitMutex);
    }
}

int main() {
    SDL_Window win{0};
    WindowDesc desc{};
    std::string err;

    // Case 1: Vulkan window on kmsdrm with no KMSDRM window properties set.
    g_driver = "kmsdrm"; g_dev_idx = -1; g_drm_fd = -1;
    assert(DetermineVulkanWindowSystem(&win, &desc, &err));
    assert(desc.winsys == WINDOWSYSTEM_DISPLAY);
    assert((intptr_t)desc.data1 == -1);
    assert((intptr_t)desc.data2 == -1);

    // Case 2: KMSDRM window exposing explicit device index and DRM fd properties.
    g_driver = "kmsdrm"; g_dev_idx = 1; g_drm_fd = 7;
    desc = {};
    assert(DetermineVulkanWindowSystem(&win, &desc, &err));
    assert(desc.winsys == WINDOWSYSTEM_DISPLAY);
    assert((intptr_t)desc.data1 == 1);
    assert((intptr_t)desc.data2 == 7);

    // Case 3: Non-kmsdrm driver with no X11/Wayland properties must still fail.
    g_driver = "dummy"; g_dev_idx = -1; g_drm_fd = -1;
    desc = {}; err.clear();
    assert(!DetermineVulkanWindowSystem(&win, &desc, &err));
    assert(!err.empty());

    // Case 4: HasLinuxDesktopSession() gates desktop helpers on KMSDRM/headless sessions.
    unsetenv("DISPLAY");
    unsetenv("WAYLAND_DISPLAY");
    g_driver = "kmsdrm";
    assert(!HasLinuxDesktopSession());
    setenv("DISPLAY", ":0", 1);
    setenv("WAYLAND_DISPLAY", "wayland-0", 1);
    assert(!HasLinuxDesktopSession());
    g_driver = "dummy";
    assert(!HasLinuxDesktopSession());
    g_driver = "x11";
    assert(HasLinuxDesktopSession());
    unsetenv("WAYLAND_DISPLAY");
    assert(HasLinuxDesktopSession());
    unsetenv("DISPLAY");
    assert(!HasLinuxDesktopSession());
    g_driver = "wayland";
    assert(!HasLinuxDesktopSession());
    setenv("WAYLAND_DISPLAY", "wayland-0", 1);
    assert(HasLinuxDesktopSession());
    g_driver = nullptr;
    assert(HasLinuxDesktopSession());
    unsetenv("WAYLAND_DISPLAY");
    assert(!HasLinuxDesktopSession());

    // Case 5: portable-file-dialogs uses _exit(1) after fork() on execvp failure so
    // multi-threaded processes do not deadlock inside atexit/static destructors.
    std::atexit(ChildAtExitMustNotRun);
    std::thread holder([]() {
        std::lock_guard<std::mutex> lock(g_atexitMutex);
        g_lockHeld.store(true);
        while (!g_releaseLock.load()) {
            usleep(1000);
        }
    });
    while (!g_lockHeld.load()) {
        usleep(1000);
    }
    g_armAtExit = true;
    {
        pfd::internal::executor ex;
        ex.start_process({"/nonexistent-pfd-helper-binary"});
        assert(ex.result() == "");
    }
    g_armAtExit = false;
    g_releaseLock.store(true);
    holder.join();
    return 0;
}
EOF
g++ -std=c++17 -pthread -DVK_USE_PLATFORM_DISPLAY_KHR -I"$work/sdlutil-test" -I"$src" -I"$work/build" \
    "$src/SDL/SDLUtil.cpp" "$work/sdlutil-test/test_sdlutil.cpp" -o "$work/sdlutil-test/test_sdlutil"
"$work/sdlutil-test/test_sdlutil"

# Unit-test OverlayFileSystem (copy-on-write host0: overlay over read-only lower dir).
mkdir -p "$work/overlay-test"
cat <<'EOF' > "$work/overlay-test/test_overlay_fs.cpp"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "Common/Data/Text/I18n.h"
#include "Common/File/FileUtil.h"
#include "Common/File/VFS/VFS.h"
#include "Common/Log.h"
#include "Common/Serialize/Serializer.h"
#include "Common/System/OSD.h"
#include "Core/CoreTiming.h"
#include "Core/ELF/ParamSFO.h"
#include "Core/FileSystems/OverlayFileSystem.h"
#include "Core/HW/MemoryStick.h"
#include "Core/Replay.h"
#include "Core/System.h"
#include "Core/Util/PathUtil.h"

static bool g_logEnabledVal = false;
bool *g_bLogEnabledSetting = &g_logEnabledVal;
LogChannel g_log[(size_t)Log::NUMBER_OF_LOGS];
void GenericLog(Log, LogLevel, const char *, int, const char *, ...) {}
bool HandleAssert(bool, const char *, const char *, int, const char *, const char *, ...) { return false; }
namespace Reporting {
void ReportMessage(const char *, ...) {}
bool ShouldLogNTimes(const char *, int) { return false; }
}
namespace CoreTiming {
u64 GetGlobalTimeUs() { return 0; }
}
void MemoryStick_NotifyWrite() {}
uint32_t ReplayApplyDisk(ReplayAction, uint32_t result, uint64_t) { return result; }
uint64_t ReplayApplyDisk64(ReplayAction, uint64_t result, uint64_t) { return result; }
uint32_t ReplayApplyDiskRead(void *, uint32_t readSize, uint32_t, bool, uint64_t) { return readSize; }
uint64_t ReplayApplyDiskWrite(const void *, uint64_t writeSize, uint64_t, bool *, bool, uint64_t) { return writeSize; }
PSPFileInfo ReplayApplyDiskFileInfo(const PSPFileInfo &data, uint64_t) { return data; }
std::vector<PSPFileInfo> ReplayApplyDiskListing(const std::vector<PSPFileInfo> &data, uint64_t) { return data; }
void Compatibility::Clear() { memset(&flags_, 0, sizeof(flags_)); }
CoreParameter g_CoreParameter{};
ParamSFOData g_paramSFO{};
std::string ParamSFOData::GetDiscID() { return ""; }
VFS g_VFS{};
void VFS::Clear() {}
uint8_t *VFS::ReadFile(std::string_view, size_t *) { return nullptr; }
bool VFS::GetFileListing(std::string_view, std::vector<File::FileInfo> *, const char *) { return false; }
bool VFS::GetFileInfo(std::string_view, File::FileInfo *) { return false; }
OnScreenDisplay g_OSD{};
OnScreenDisplay::~OnScreenDisplay() {}
void OnScreenDisplay::Show(OSDType, std::string_view, std::string_view, std::string_view, float, const char *) {}
std::shared_ptr<I18NCategory> GetI18NCategory(I18NCat) { return nullptr; }
std::string_view I18NCategory::T(std::string_view key, std::string_view def) { return def.empty() ? key : def; }
Path GetSysDirectory(PSPDirectories) { return Path("/tmp"); }
bool HasParentDirComponent(std::string_view path) {
    size_t i = 0;
    while (i < path.size()) {
        size_t slash = path.find_first_of("/\\", i);
        size_t end = (slash == std::string_view::npos) ? path.size() : slash;
        if (path.substr(i, end - i) == "..") return true;
        if (slash == std::string_view::npos) break;
        i = slash + 1;
    }
    return false;
}

struct SimpleHandleAllocator : public IHandleAllocator {
    u32 next_ = 100;
    u32 GetNewHandle() override { return next_++; }
    void FreeHandle(u32) override {}
};

static std::string ReadAll(OverlayFileSystem &fs, const std::string &path) {
    int h = fs.OpenFile(path, FILEACCESS_READ);
    assert(h > 0);
    std::string out;
    u8 buf[256];
    for (;;) {
        size_t n = fs.ReadFile((u32)h, buf, sizeof(buf));
        if (n == 0) break;
        out.append((const char *)buf, n);
    }
    fs.CloseFile((u32)h);
    return out;
}

static void WriteAll(OverlayFileSystem &fs, const std::string &path, const std::string &data, FileAccess mode = (FileAccess)(FILEACCESS_WRITE | FILEACCESS_CREATE | FILEACCESS_TRUNCATE)) {
    int h = fs.OpenFile(path, mode);
    assert(h > 0);
    if (!data.empty()) {
        size_t w = fs.WriteFile((u32)h, (const u8 *)data.data(), (s64)data.size());
        assert(w == data.size());
    }
    fs.CloseFile((u32)h);
}

static std::string ReadHostFile(const Path &p) {
    std::string s;
    assert(File::ReadTextFileToString(p, &s));
    return s;
}

static bool ListingHas(const std::vector<PSPFileInfo> &list, const std::string &name) {
    for (const auto &e : list) {
        if (e.name == name) return true;
    }
    return false;
}

static void AssertNoWhiteoutLeaked(const std::vector<PSPFileInfo> &list) {
    for (const auto &e : list) {
        assert(e.name.rfind(".wh.", 0) != 0);
        assert(e.name.rfind(".WH.", 0) != 0);
    }
}

int main() {
    char tmpl[] = "/tmp/ppsspp-overlay-test-XXXXXX";
    char *rootC = mkdtemp(tmpl);
    assert(rootC != nullptr);
    const Path root(rootC);
    const Path lower = root / "lower";
    const Path upper = root / "upper";

    assert(File::CreateFullPath(lower / "Data"));
    assert(File::CreateFullPath(lower / "OldDir"));
    assert(File::CreateFullPath(lower / "OldNested"));
    assert(File::CreateFullPath(lower / "MergeDir"));
    assert(File::CreateFullPath(lower / "LowerCaseDir/nested"));
    assert(File::WriteStringToFile(false, "EBOOT_BYTES", lower / "EBOOT.PBP"));
    assert(File::WriteStringToFile(false, "cfg=v1\n", lower / "Data/Config.ini"));
    assert(File::WriteStringToFile(false, "orig_shadow", lower / "Data/LowerOnly.cfg"));
    assert(File::WriteStringToFile(false, "secret_old", lower / "OldDir/secret.bin"));
    assert(File::WriteStringToFile(false, "secret_nested", lower / "OldNested/secret.bin"));
    assert(File::WriteStringToFile(false, "rename_payload", lower / "rename_me.dat"));
    assert(File::WriteStringToFile(false, "cant_read_me", lower / "unreadable.dat"));
    assert(File::WriteStringToFile(false, "merge_lower", lower / "MergeDir/lower.txt"));
    assert(File::WriteStringToFile(false, "nested_payload", lower / "LowerCaseDir/nested/item.txt"));

    chmod((lower / "EBOOT.PBP").c_str(), 0444);
    chmod((lower / "Data/Config.ini").c_str(), 0444);
    chmod((lower / "Data/LowerOnly.cfg").c_str(), 0444);
    chmod((lower / "OldDir/secret.bin").c_str(), 0444);
    chmod((lower / "OldNested/secret.bin").c_str(), 0444);
    chmod((lower / "rename_me.dat").c_str(), 0444);
    chmod((lower / "unreadable.dat").c_str(), 0000);
    chmod((lower / "MergeDir/lower.txt").c_str(), 0444);
    chmod((lower / "LowerCaseDir/nested/item.txt").c_str(), 0444);
    chmod((lower / "Data").c_str(), 0555);
    chmod((lower / "OldDir").c_str(), 0555);
    chmod((lower / "OldNested").c_str(), 0555);
    chmod((lower / "MergeDir").c_str(), 0555);
    chmod((lower / "LowerCaseDir/nested").c_str(), 0555);
    chmod((lower / "LowerCaseDir").c_str(), 0555);
    chmod(lower.c_str(), 0555);

    SimpleHandleAllocator hAlloc;
    {
        OverlayFileSystem fs(&hAlloc, lower, upper, FileSystemFlags::SIMULATE_FAT32 | FileSystemFlags::CARD);

        // 1. Read lower files + case-insensitive lookup.
        assert(ReadAll(fs, "EBOOT.PBP") == "EBOOT_BYTES");
        assert(ReadAll(fs, "eboot.pbp") == "EBOOT_BYTES");
        assert(ReadAll(fs, "data/config.ini") == "cfg=v1\n");
        assert(fs.GetFileInfo("Data/Config.ini").exists);
        assert(fs.GetFileInfo("Data/Config.ini").access == 0664);

        // 2. Create new save file (SHOTTRIK pattern).
        WriteAll(fs, "SHOT_A.SAV", "SCORE=9999");
        assert(ReadAll(fs, "SHOT_A.SAV") == "SCORE=9999");
        assert(ReadAll(fs, "shot_a.sav") == "SCORE=9999");
        assert(File::Exists(upper / "SHOT_A.SAV"));
        assert(!File::Exists(lower / "SHOT_A.SAV"));

        // 3. Copy-on-write modify, append, and truncate lower file without mutating lower.
        WriteAll(fs, "data/config.ini", "cfg=v2\n", (FileAccess)(FILEACCESS_WRITE | FILEACCESS_APPEND));
        assert(ReadAll(fs, "Data/Config.ini") == "cfg=v1\ncfg=v2\n");
        assert(ReadHostFile(lower / "Data/Config.ini") == "cfg=v1\n");

        WriteAll(fs, "Data/Config.ini", "short", (FileAccess)(FILEACCESS_WRITE | FILEACCESS_TRUNCATE));
        assert(ReadAll(fs, "Data/Config.ini") == "short");
        assert(ReadHostFile(lower / "Data/Config.ini") == "cfg=v1\n");

        // 4. Write into existing lower subdir vs missing parent.
        WriteAll(fs, "Data/slot1.sav", "SLOT1");
        assert(ReadAll(fs, "Data/slot1.sav") == "SLOT1");
        assert(fs.OpenFile("NoSuchDir/foo.sav", (FileAccess)(FILEACCESS_WRITE | FILEACCESS_CREATE)) < 0);

        // 5. Merged GetDirListing deduplication & no whiteout leakage.
        bool exists = false;
        auto dataList = fs.GetDirListing("Data", &exists);
        assert(exists);
        AssertNoWhiteoutLeaked(dataList);
        int cfgCount = 0;
        for (const auto &e : dataList) {
            if (e.name == "Config.ini" || e.name == "CONFIG.INI") cfgCount++;
        }
        assert(cfgCount == 1);
        assert(ListingHas(dataList, "SLOT1.SAV") || ListingHas(dataList, "slot1.sav"));

        // 6. RemoveFile whiteout + recreate clearing whiteout + O_CREAT|O_EXCL.
        assert(fs.RemoveFile("Data/Config.ini"));
        assert(!fs.GetFileInfo("Data/Config.ini").exists);
        assert(fs.OpenFile("Data/Config.ini", FILEACCESS_READ) < 0);
        dataList = fs.GetDirListing("Data", &exists);
        assert(exists);
        AssertNoWhiteoutLeaked(dataList);
        assert(!ListingHas(dataList, "Config.ini") && !ListingHas(dataList, "CONFIG.INI"));
        assert(ReadHostFile(lower / "Data/Config.ini") == "cfg=v1\n");

        assert(fs.OpenFile("EBOOT.PBP", (FileAccess)(FILEACCESS_WRITE | FILEACCESS_CREATE | FILEACCESS_EXCL)) < 0);
        int exclH = fs.OpenFile("Data/Config.ini", (FileAccess)(FILEACCESS_WRITE | FILEACCESS_CREATE | FILEACCESS_EXCL));
        assert(exclH > 0);
        assert(fs.WriteFile((u32)exclH, (const u8 *)"reborn", 6) == 6);
        fs.CloseFile((u32)exclH);
        assert(ReadAll(fs, "Data/Config.ini") == "reborn");

        // 7. RmDir + MkDir opaque directory (both direct and nested MkDir over whited-out ancestor).
        assert(fs.RmDir("OldDir"));
        assert(!fs.GetFileInfo("OldDir").exists);
        assert(!fs.GetFileInfo("OldDir/secret.bin").exists);
        assert(fs.MkDir("OldDir"));
        assert(fs.GetFileInfo("OldDir").exists);
        assert(!fs.GetFileInfo("OldDir/secret.bin").exists);
        auto oldList = fs.GetDirListing("OldDir", &exists);
        assert(exists);
        AssertNoWhiteoutLeaked(oldList);
        assert(!ListingHas(oldList, "secret.bin") && !ListingHas(oldList, "SECRET.BIN"));
        WriteAll(fs, "OldDir/fresh.bin", "NEW");
        assert(ReadAll(fs, "OldDir/fresh.bin") == "NEW");

        assert(fs.RmDir("OldNested"));
        assert(fs.MkDir("OldNested/deep"));
        assert(!fs.GetFileInfo("OldNested/secret.bin").exists);
        assert(fs.GetFileInfo("OldNested/deep").exists);

        // 8. RenameFile / MoveFileToPath (including case-colliding target and case-only dir rename).
        WriteAll(fs, "save.tmp", "ATOMIC_V2");
        assert(fs.MoveFileToPath("save.tmp", "shot_a.sav") == 0);
        assert(!fs.GetFileInfo("save.tmp").exists);
        assert(ReadAll(fs, "SHOT_A.SAV") == "ATOMIC_V2");
        auto rootList = fs.GetDirListing("", &exists);
        assert(exists);
        int shotCount = 0;
        for (const auto &e : rootList) {
            if (e.name == "SHOT_A.SAV" || e.name == "shot_a.sav") shotCount++;
        }
        assert(shotCount == 1);

        WriteAll(fs, "Data/cfg.tmp", "SHADOWED_V2");
        assert(fs.RenameFile("Data/cfg.tmp", "LowerOnly.cfg") == 0);
        assert(ReadAll(fs, "Data/LowerOnly.cfg") == "SHADOWED_V2");
        assert(ReadHostFile(lower / "Data/LowerOnly.cfg") == "orig_shadow");

        assert(fs.MoveFileToPath("rename_me.dat", "renamed.dat") == 0);
        assert(!fs.GetFileInfo("rename_me.dat").exists);
        assert(ReadAll(fs, "renamed.dat") == "rename_payload");
        assert(ReadHostFile(lower / "rename_me.dat") == "rename_payload");

        WriteAll(fs, "MergeDir/upper.txt", "merge_upper");
        // Keep an upper file handle open across a directory move; writes must land in MovedDir.
        int openInDir = fs.OpenFile("MergeDir/open_save.dat", (FileAccess)(FILEACCESS_READ | FILEACCESS_WRITE | FILEACCESS_CREATE | FILEACCESS_TRUNCATE));
        assert(openInDir > 0);
        assert(fs.WriteFile((u32)openInDir, (const u8 *)"PART1_", 6) == 6);
        assert(fs.MoveFileToPath("MergeDir", "MovedDir") == 0);
        assert(fs.WriteFile((u32)openInDir, (const u8 *)"PART2", 5) == 5);
        fs.CloseFile((u32)openInDir);
        assert(!fs.GetFileInfo("MergeDir").exists);
        assert(!fs.GetFileInfo("MergeDir/lower.txt").exists);
        assert(ReadAll(fs, "MovedDir/lower.txt") == "merge_lower");
        assert(ReadAll(fs, "MovedDir/upper.txt") == "merge_upper");
        assert(ReadAll(fs, "MovedDir/open_save.dat") == "PART1_PART2");
        assert(fs.MoveFileToPath("MovedDir", "MovedDir/sub") < 0);

        // Failed copy during rename over an existing upper save must preserve the destination.
        WriteAll(fs, "precious.sav", "PRECIOUS_SAVE");
        bool droppedToNobody = false;
        if (geteuid() == 0) {
            chmod(root.c_str(), 0755);
            assert(chown(upper.c_str(), 65534, 65534) == 0);
            assert(chown((upper / "precious.sav").c_str(), 65534, 65534) == 0);
            assert(seteuid(65534) == 0);
            droppedToNobody = true;
        }
        assert(fs.MoveFileToPath("unreadable.dat", "precious.sav") < 0);
        if (droppedToNobody) {
            assert(seteuid(0) == 0);
            assert(chown(upper.c_str(), 0, 0) == 0);
            assert(chown((upper / "precious.sav").c_str(), 0, 0) == 0);
        }
        assert(ReadAll(fs, "precious.sav") == "PRECIOUS_SAVE");
        assert(fs.GetFileInfo("unreadable.dat").exists);

        assert(fs.MoveFileToPath("LowerCaseDir", "LOWERCASEDIR") == 0);
        assert(ReadAll(fs, "LOWERCASEDIR/nested/item.txt") == "nested_payload");

        // 9. FreeDiskSpace returns upper's free space.
        assert(fs.FreeDiskSpace("/") > 0);

        // 10. Path traversal & whiteout name rejection.
        assert(fs.OpenFile("../escape.txt", (FileAccess)(FILEACCESS_WRITE | FILEACCESS_CREATE)) < 0);
        assert(fs.OpenFile(".wh.EBOOT.PBP", (FileAccess)(FILEACCESS_WRITE | FILEACCESS_CREATE)) < 0);
        assert(fs.OpenFile("OldDir/.wh..wh..opq", FILEACCESS_READ) < 0);
        assert(!fs.MkDir("../evil"));
        assert(!fs.RemoveFile(".wh.rename_me.dat"));

        // 11. DoState savestate round-trip on open upper and lower handles.
        int hLower = fs.OpenFile("EBOOT.PBP", FILEACCESS_READ);
        int hUpper = fs.OpenFile("SHOT_A.SAV", FILEACCESS_READ);
        assert(hLower > 0 && hUpper > 0);
        assert(fs.SeekFile((u32)hLower, 6, FILEMOVE_BEGIN) == 6);
        assert(fs.SeekFile((u32)hUpper, 7, FILEMOVE_BEGIN) == 7);

        size_t sz = 0;
        {
            u8 *nullPtr = nullptr;
            PointerWrap pw(&nullPtr, PointerWrap::MODE_MEASURE);
            fs.DoState(pw);
            sz = (size_t)(nullPtr - (u8 *)nullptr);
        }
        std::vector<u8> stateBuf(sz);
        {
            u8 *ptr = stateBuf.data();
            PointerWrap pw(&ptr, PointerWrap::MODE_WRITE);
            fs.DoState(pw);
        }

        OverlayFileSystem fsRestored(&hAlloc, lower, upper, FileSystemFlags::SIMULATE_FAT32 | FileSystemFlags::CARD);
        {
            u8 *ptr = stateBuf.data();
            PointerWrap pw(&ptr, PointerWrap::MODE_READ);
            fsRestored.DoState(pw);
        }
        u8 b1[16] = {}, b2[16] = {};
        assert(fsRestored.ReadFile((u32)hLower, b1, 5) == 5 && std::memcmp(b1, "BYTES", 5) == 0);
        assert(fsRestored.ReadFile((u32)hUpper, b2, 2) == 2 && std::memcmp(b2, "V2", 2) == 0);
        fsRestored.CloseFile((u32)hLower);
        fsRestored.CloseFile((u32)hUpper);
        fs.CloseFile((u32)hLower);
        fs.CloseFile((u32)hUpper);
    }

    // 12. Persistence across fresh OverlayFileSystem instance.
    {
        OverlayFileSystem fs2(&hAlloc, lower, upper, FileSystemFlags::SIMULATE_FAT32 | FileSystemFlags::CARD);
        assert(ReadAll(fs2, "SHOT_A.SAV") == "ATOMIC_V2");
        assert(ReadAll(fs2, "Data/Config.ini") == "reborn");
        assert(!fs2.GetFileInfo("rename_me.dat").exists);
        assert(ReadAll(fs2, "renamed.dat") == "rename_payload");
        assert(!fs2.GetFileInfo("OldDir/secret.bin").exists);
        assert(ReadAll(fs2, "OldDir/fresh.bin") == "NEW");
        assert(!fs2.GetFileInfo("OldNested/secret.bin").exists);
        assert(ReadAll(fs2, "LOWERCASEDIR/nested/item.txt") == "nested_payload");
    }

    chmod(lower.c_str(), 0755);
    chmod((lower / "unreadable.dat").c_str(), 0644);
    chmod((lower / "Data").c_str(), 0755);
    chmod((lower / "OldDir").c_str(), 0755);
    chmod((lower / "OldNested").c_str(), 0755);
    chmod((lower / "MergeDir").c_str(), 0755);
    chmod((lower / "LowerCaseDir").c_str(), 0755);
    chmod((lower / "LowerCaseDir/nested").c_str(), 0755);
    File::DeleteDirRecursively(root);
    return 0;
}
EOF
g++ -std=c++17 -ffunction-sections -fdata-sections -Wl,--gc-sections \
    -I"$src" -I"$src/Common" -I"$work/build" -I"$src/ext/snappy" -I"$src/ext/zstd/lib" \
    "$work/overlay-test/test_overlay_fs.cpp" \
    "$src/Core/FileSystems/OverlayFileSystem.cpp" \
    "$src/Core/FileSystems/DirectoryFileSystem.cpp" \
    "$src/Core/FileSystems/FileSystem.cpp" \
    "$src/Common/File/FileUtil.cpp" \
    "$src/Common/File/Path.cpp" \
    "$src/Common/File/DirListing.cpp" \
    "$src/Common/File/DiskFree.cpp" \
    "$src/Common/File/AndroidContentURI.cpp" \
    "$src/Common/StringUtils.cpp" \
    "$src/Common/Data/Encoding/Utf8.cpp" \
    "$src/Common/Serialize/Serializer.cpp" \
    "$src/Common/SysError.cpp" \
    "$src/Common/Buffer.cpp" \
    "$src/Common/Net/URL.cpp" \
    -o "$work/overlay-test/test_overlay_fs"
"$work/overlay-test/test_overlay_fs"

# Stage outputs
cp "$work/build/PPSSPPSDL" "/out/$sdl_bin_out"
cp "$work/build/PPSSPPHeadless" "/out/$headless_bin_out"
strip --strip-unneeded "/out/$sdl_bin_out" "/out/$headless_bin_out"
chmod 755 "/out/$sdl_bin_out" "/out/$headless_bin_out"

# Verify assets and replacement fonts exist in CMake's staged assets directory.
[ -f "$work/build/assets/ppge_atlas.zim" ] || { echo "missing ppge_atlas.zim" >&2; exit 1; }
[ -f "$work/build/assets/flash0/font/ltn0.pgf" ] || { echo "missing flash0/font/ltn0.pgf" >&2; exit 1; }
rm -rf "$work/build/assets/.git"* "$work/build/assets/mime" "$work/build/assets/lang/README.md"

tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --owner=0 --group=0 --numeric-owner \
    -cf "/out/$assets_tar_out" -C "$work/build" assets

# Stage pspautotests (CPU/ALU/FPU/LSU + test harness) for smoke tests.
[ -f "$src/pspautotests/tests/cpu/cpu_alu/cpu_alu.prx" ] || { echo "missing pspautotests cpu_alu.prx" >&2; exit 1; }
tar --sort=name --mtime="@${SOURCE_DATE_EPOCH}" --owner=0 --group=0 --numeric-owner \
    -cf "/out/$tests_tar_out" -C "$src/pspautotests" LICENSE.txt tests

{
    cat "$src/LICENSE.TXT"
    echo ""
    echo "================================================================"
    echo "Vendored FFmpeg (ext/ffmpeg)"
    echo "================================================================"
    cat "$src/ext/ffmpeg/README.md"
    echo ""
    cat "$src/ext/ffmpeg/COPYING.LGPLv2.1"
} > "/out/$copyright_out"
