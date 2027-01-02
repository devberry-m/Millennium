/*
 * How one frame of this game runs. The framework's beam driver
 * (runner/src/beam_frame_driver.h) does it: a frame is one picture, cut where
 * vertical blank begins, with interrupts taken where the beam meets them.
 * What this game needs on top of that is in patches/tasks.c.
 */

#include "game_rtl.h"

#include <string.h>

#include "beam_frame_driver.h"
#include "common_rtl.h"
#include "cpu_state.h"
#include "snes/interp_bridge.h"
#include "game/foresight.h"
#include "gfx/layers.h"
#include "gfx/soften.h"
#include "patches/auto_walk.h"
#include "patches/tap.h"
#include "patches/game_state.h"
#include "patches/gameplay.h"
#include "patches/messages.h"
#include "patches/randomizer.h"
#include "patches/roster.h"
#include "patches/run.h"
#include "patches/state_tail.h"
#include "patches/tasks.h"
#include "remaster/classic.h"
#include "remaster/log.h"
#include "remaster/lower.h"
#include "remaster/remaster.h"
#include "remaster/ui.h"
#include "rom/release.h"
#include "ui/box.h"
#include "ui/achievements.h"
#include "ui/narrate.h"

/* The Terminal clears a file, copies it, sums it and marks the last file across several frames.
 * Between frames only the previous complete image may reach the host (including Android background
 * saves and a console reset). Put the work in progress back only for the next guest frame. */
enum { kSaveBytes = 2 * 0x1000 };
static uint8_t s_partial[kSaveBytes];

static bool WritingFile(uint32_t pc)
{
    pc = MilRelease_First(pc & 0x7FFFFF);
    return (pc >= 0x2A8ECC && pc <= 0x2A8EF7) || (pc >= 0x2A94C7 && pc < 0x2A959B);
}

static bool InTerminalWrite(void)
{
    uint32_t pc;
    bool wai;
    snes_beam_frame_driver_get_position(&pc, &wai);
    return WritingFile(pc);
}

/* After Yes the main task yields for one frame to erase the prompt. Its return addresses
 * distinguish Yes ($03:B8FA) from No, and the Terminal ($2A:8EBB) from other questions.
 * Restoring that frame would start a write without any further input. */
static uint32_t Address(const uint8_t *low, uint8_t bank)
{
    return MilRelease_First((uint32_t)(low[0] | low[1] << 8 | bank << 16));
}

static bool SaveConfirmed(const uint8_t *ram)
{
    const int sp = ram[0x1914] | ram[0x1915] << 8;
    return Address(ram + 0x190C, ram[0x1900]) == 0x2AA38D && sp <= 0x1F7F - 11 &&
           Address(ram + sp + 2, ram[sp + 4]) == 0x03B8FA && Address(ram + sp + 9, ram[sp + 11]) == 0x2A8EBB;
}

static bool SnapshotAllowed(void)
{
    return RtlIsRollbackSave() || RtlIsRollbackLoad() || (!InTerminalWrite() && !SaveConfirmed(g_ram));
}

/* Before the program ends: a save that the player has just confirmed would be missing from the file otherwise, and
 * Autosave could not keep a state either. */
bool GameFinishSaving(void)
{
    enum { kMost = 120 };
    for (int i = 0; i < kMost && !SnapshotAllowed(); i++) RtlRunFrame(0);
    return SnapshotAllowed();
}

bool GameBeforeReset(void)
{
    if (!GameFinishSaving()) {
        MilUi_Notify("The game is still saving. Reset again in a moment.", MilTheme_Bad());
        return false;
    }
    MilRun_FlushStore();
    return true;
}

/* Each rollback point needs its own copy of the interrupted write. A zero length would
 * signal failure to the host, so ordinary frames carry one empty byte. */
static size_t PartialBound(void) { return sizeof(s_partial); }

static size_t SavePartial(void *out, size_t capacity)
{
    const size_t size = InTerminalWrite() ? sizeof(s_partial) : 1;
    if (capacity < size) return 0;
    if (size == 1) *(uint8_t *)out = 0;
    else memcpy(out, s_partial, size);
    return size;
}

static int LoadPartial(const void *in, size_t size)
{
    if (!InTerminalWrite()) return size == 1;
    if (size != sizeof(s_partial)) return 0;
    memcpy(s_partial, in, size);
    return 1;
}

void GameRunOneFrame(void)
{
    static uint8_t complete[kSaveBytes];
    const bool files = g_sram && g_sram_size >= kSaveBytes;
    if (files) {
        memcpy(complete, g_sram, sizeof(complete));
        if (InTerminalWrite()) memcpy(g_sram, s_partial, sizeof(s_partial));
    }
    snes_beam_frame_driver_run_frame();
    if (files && InTerminalWrite()) {
        memcpy(s_partial, g_sram, sizeof(s_partial));
        memcpy(g_sram, complete, sizeof(complete));
    }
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
    MilClassic_Forget();
    MilLower_Forget();
    MilUi_ForgetFusion();
}

void GameSessionReset(void)
{
    snes_beam_frame_driver_reset();
    MilTasks_Reset();
    MilMessages_Forget();
    ForgetThePast(true);
    MilAchievements_Restarted();
}

/* The console's reset line also sets registers of the processor, which the framework's reset leaves as they were. The
 * game relies on data bank 0 from its first write on: with that of a task that was interrupted, it hangs at the first
 * logo. */
static void HardwareReset(void)
{
    g_cpu.D = 0;
    g_cpu.DB = 0;
    g_cpu.PB = 0;
    g_cpu.P = CPU_P_M | CPU_P_X | CPU_P_I;
    cpu_p_to_mirrors(&g_cpu);
    g_cpu.emulation = 1;
    interp_bridge_irq_poll_reset();
    GameSessionReset();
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
    if (!RtlIsRollbackLoad()) {
        /* Older snapshots can resume halfway through a write to a now protected slot.
         * In the validated beam-frame-state-v2 header, magic and size precede the PC. */
        uint32_t pc;
        size_t wram;
        const size_t guest = RtlSnapshotGuestLayout(NULL, &wram);
        if (!guest || guest > size || size - guest < 3 * sizeof(pc) ||
            wram > guest || guest - wram < sizeof(g_ram)) return false;
        memcpy(&pc, (const uint8_t *)data + guest + 2 * sizeof(pc), sizeof(pc));
        if (WritingFile(pc) || SaveConfirmed((const uint8_t *)data + wram)) return false;
        /* It holds addresses in the code, and those are different in each release of the ROM. */
        if (MilStateTail_Release(data, size) != MilRelease_Number()) return false;
        MilRun_StateComes();
    }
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
    MilAchievements_StateLoaded(MilRun_IsResuming());
    MilRandomizer_Update();
}

const RtlGameInfo kGameInfo = {
    .title = "millennium",
    .initialize = &MilTasks_Init,
    .run_frame = &GameRunOneFrame,
    .draw_ppu_frame = &GameDrawPpuFrame,
    .save_name_prefix = "save",
    .session_reset = &GameSessionReset,
    .hardware_reset = &HardwareReset,
    .state_save_extra = &SaveState,
    .state_load_extra = &LoadState,
    .on_state_loaded = &OnStateLoaded,
    .snapshot_guard_identity = &snes_beam_frame_driver_state_identity,
    .snapshot_preflight = &StateIsSound,
    .snapshot_allowed = &SnapshotAllowed,
    .exec_state_bound = &PartialBound,
    .exec_state_save = &SavePartial,
    .exec_state_load = &LoadPartial,
};
