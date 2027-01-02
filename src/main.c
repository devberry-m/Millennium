/*
 * The desktop program. The framework's host (snesrecomp/runner/src/desktop/host_main.h)
 * does the work: launcher, ROM check, window, audio, gamepads and save states.
 * This file only names the game and connects our own hooks.
 */

#include <stdlib.h>

#include "host_main.h"
#include "common_rtl.h"
#include "game_rtl.h"
#include "config/runtime_config.h"
#include "patches/gameplay.h"
#include "rom/accept.h"
#include "setup.h"
#ifdef __ANDROID__
#include "ui/android.h"
#endif
#include "ui/achievements.h"
#include "ui/capture.h"
#include "ui/menu_pad.h"
#include "ui/overlay.h"
#include "ui/second_window.h"
#include "ui/settings_menu.h"
#include "ui/sign_in.h"
#include "ui/window_icon.h"
#ifdef RECOMP_LAUNCHER
#include "recomp_launcher.h"
#endif
#include "snesrecomp_rom_identity.h"  /* generated from rom_identity.txt */

#ifndef __ANDROID__
#define SDL_MAIN_HANDLED 1
#endif
#include "desktop/sdl_compat.h"
#ifdef __ANDROID__
/* SDLActivity loads libmain.so and dlsyms its SDL_main. */
#define main SDL_main
#endif

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

/* The game's frames make the sound, and the host drops the time that late frames
 * lose. On a busy computer the sound waiting for the speakers then ran out again
 * and again, and the music crackled. While less than this is waiting, the host
 * keeps the lost time and catches up. cmake/patch_framework.cmake has the rest. */
enum { kSoundReserve = 32040 * 80 / 1000 };  /* 80 ms of the usual 100 */

static int SoundIsShort(void)
{
    /* For tests that compare every picture: catching up leaves some out. */
    static int all_pictures = -1;
    if (all_pictures < 0) all_pictures = getenv("MIL_ALL_PICTURES") != NULL;
    if (all_pictures) return 0;
    RtlApuLock();
    const uint32_t waiting = RtlAudioQueuedNatives();
    RtlApuUnlock();
    return waiting < kSoundReserve;
}

static void Attach(SDL_Window *window)
{
    MilWindowIcon_Set(window);
    MilMenuPad_Attach(window);
    MilSecond_Attach(window);
    MilSignIn_Attach(window);
}

#ifdef RECOMP_LAUNCHER
static void ConfigureLauncher(struct RecompLauncherCGameInfo *info)
{
    if (info) info->window_icon_path = MilWindowIcon_LauncherPath();
}
#endif

static void Shutdown(void)
{
#ifdef __ANDROID__
    MilAndroid_Stop();
#endif
    MilCapture_Quit();
    MilAchievements_Quit();
}

static SnesDesktopHostGame s_host = {
    .display_name        = "Millennium",
    .window_title        = "Millennium",
    .launcher_title      = "Millennium Launcher",
    .region              = SNESRECOMP_ROM_REGION,
    .rom_file            = SNESRECOMP_ROM_FILE,
    .game_id             = SNESRECOMP_ROM_GAME_ID,
    .build_version       = SNES_GAME_VERSION,
    .game_info           = &kGameInfo,
    .num_players         = 1,
    /* Battery-backed SRAM shows the launcher's SAVES panel. Leave NULL for a
     * title without one. The path is exe-relative. */
    .sram_path           = "saves/save.srm",
    .after_config        = &MilConfig_Load,
    .on_rom_loaded       = &MilAccept_Loaded,
    .before_run_frame    = &MilGameplay_BeforeFrame,
    .keep_pacing_debt    = &SoundIsShort,
    .present_frame       = &MilOverlay_Present,
    .compute_viewport    = &MilOverlay_ComputeViewport,
    .handle_event        = &MilOverlay_HandleEvent,
    .poll_pause          = &MilMenu_PollPause,
    .attach_window       = &Attach,
#ifdef RECOMP_LAUNCHER
    .configure_launcher  = &ConfigureLauncher,
#endif
    .secondary_view      = &MilSecond_View,
    .on_shutdown         = &Shutdown,
};

#ifndef __ANDROID__
#undef main   /* desktop: keep plain main() even if SDL_main.h remapped it */
#endif
int main(int argc, char **argv)
{
#ifdef __ANDROID__
    MilAndroid_Start();
#endif
#ifdef SNESRECOMP_SETUP_HOST
    const int code = MilSetup_Run(argc, argv);
    if (code >= 0) return code;
#endif
    MilAccept_Tell(&s_host);
    return snesrecomp_desktop_main(&s_host, argc, argv);
}
