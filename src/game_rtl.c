/*
 * How one frame of this game runs. The framework's beam driver
 * (runner/src/beam_frame_driver.h) does it: a frame is one picture, cut where
 * vertical blank begins, with interrupts taken where the beam meets them.
 * What this game needs on top of that is in patches/tasks.c.
 */

#include "game_rtl.h"

#include "beam_frame_driver.h"
#include "common_rtl.h"
#include "game/foresight.h"
#include "gfx/layers.h"
#include "gfx/soften.h"
#include "patches/auto_walk.h"
#include "patches/tap.h"
#include "patches/game_state.h"
#include "patches/gameplay.h"
#include "patches/messages.h"
#include "patches/roster.h"
#include "patches/run.h"
#include "patches/state_tail.h"
#include "patches/tasks.h"
#include "remaster/log.h"
#include "remaster/remaster.h"
#include "ui/box.h"
#include "ui/narrate.h"

void GameRunOneFrame(void)
{
    snes_beam_frame_driver_run_frame();
}

void GameDrawPpuFrame(void)
{
    MilLayers_DrawFrame();
}

/* What this port remembers about the moments before no longer holds. */
static void ForgetThePast(bool session_reset)
{
    MilWalk_Forget();
    MilTap_Forget();
    MilBox_Forget();
    MilGameState_Forget(session_reset);
    MilGameplay_Forget();
    MilRoster_Forget();
    MilForesight_Forget();
    MilLayers_Forget();
    MilSoften_Forget();
    MilNarrate_Forget();
    MilLog_Forget(session_reset);
    MilRemaster_Forget(session_reset);
}

void GameSessionReset(void)
{
    snes_beam_frame_driver_reset();
    MilTasks_Reset();
    MilMessages_Forget();
    ForgetThePast(true);
}

/* The framework's part, then ours. */
static void SaveState(struct SaveLoadInfo *sli)
{
    snes_beam_frame_driver_state_save(sli);
    MilStateTail_Save(sli);
    MilTasks_SaveRollback();
    MilWalk_SaveRollback();
    MilTap_SaveRollback();
    MilBox_SaveRollback();
    MilGameplay_SaveRollback();
    MilRoster_SaveRollback();
}

static void LoadState(struct SaveLoadInfo *sli, uint32_t version)
{
    snes_beam_frame_driver_state_load(sli, version);
    MilStateTail_Load(sli);
}

/* The framework expects nothing after its part. This is the last moment before a state is loaded: the save files are
 * already replaced by those of the state when LoadState is called. */
static bool StateIsSound(const void *data, size_t size)
{
    if (!snes_beam_frame_driver_state_preflight(data, size - MilStateTail_Size(data, size))) return false;
    if (!RtlIsRollbackLoad()) MilRun_StateComes();
    return true;
}

static void OnStateLoaded(uint32_t version)
{
    snes_beam_frame_driver_state_loaded(version);
    if (RtlIsRollbackLoad()) {
        MilTasks_LoadRollback();
        MilWalk_LoadRollback();
        MilTap_LoadRollback();
        MilBox_LoadRollback();
        MilGameplay_LoadRollback();
        MilRoster_LoadRollback();
        return;
    }
    MilTasks_Reset();
    ForgetThePast(false);
    MilRun_StateLoaded();
}

const RtlGameInfo kGameInfo = {
    .title = "millennium",
    .initialize = &MilTasks_Init,
    .run_frame = &GameRunOneFrame,
    .draw_ppu_frame = &GameDrawPpuFrame,
    .save_name_prefix = "save",
    .session_reset = &GameSessionReset,
    .hardware_reset = &GameSessionReset,
    .state_save_extra = &SaveState,
    .state_load_extra = &LoadState,
    .on_state_loaded = &OnStateLoaded,
    .snapshot_guard_identity = &snes_beam_frame_driver_state_identity,
    .snapshot_preflight = &StateIsSound,
};
