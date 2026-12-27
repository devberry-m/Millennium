#include "patches/tasks.h"

#include <stdbool.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "snes/interp_bridge.h"

/* Each of the game's tasks has its own stack. A yield abandons every
 * compiled routine on it; the scheduler, which is always interpreted, later
 * jumps back to the instruction after the yield. This file remembers the
 * abandoned routines and re-enters them there.
 *
 * Compiled code can only be entered from an interpreted JSR or JSL, so the
 * scheduler's final jump is redirected to one: the main loop's own call of the
 * scheduler. That call reaches MilRunTasks, which tells the two apart. */
enum {
  kSchedulerJump = 0x0082DB,  /* JML [$191E] */
  kSchedulerCall = 0x008228,  /* JSR $8299 */
  kScheduler = 0x008299,
  kFrameWait = 0x008236,      /* BIT $097C: spin until the NMI handler sets it */
  kTaskYield = 0x0082E9,
  kYieldAndMakeSpace = 0x0082DE,
  kTaskIndex = 0x191C,
  kTaskTarget = 0x191E,       /* 24-bit */
  kTasks = 2,   /* there is room for four, but the other two never start */
  kDepth = 48,
  kJumpMinusCall = 2,         /* master clocks: JML [$191E] 48, JSR $8299 46 */
  kYieldFrame = 3,            /* bytes a JSL to the yield routine pushed */
};

/* Stack pointer each task starts with. Its outermost routine never returns. */
static const uint16_t kTaskBase[kTasks] = {0x1F7F, 0x1EFF};

typedef struct Frame {
  uint16_t s;        /* stack pointer at which the routine goes on */
  uint16_t entry_s;  /* stack pointer on entry; its return address is above */
  uint8_t pushed;    /* size of that return address: 2, 3, or 0 for none */
  RecompReturn (*code)(CpuState *);
} Frame;

static Frame s_frames[kTasks][kDepth]; /* outermost first */
static int s_count[kTasks];
static bool s_entering;
static uint8_t s_under_stack[2]; /* what the borrowed JSR overwrites */

static struct {
  Frame frames[kTasks][kDepth];
  int count[kTasks];
  bool entering;
  uint8_t under_stack[2];
} s_saved;

static int CurrentTask(const CpuState *cpu) {
  return cpu->ram[kTaskIndex] < kTasks ? cpu->ram[kTaskIndex] : -1;
}

/* Called when a task yields: note its live compiled routines. */
static void Suspend(const CpuState *cpu) {
  const int task = CurrentTask(cpu);
  if (task < 0) return;
  Frame found[kDepth]; /* innermost first */
  int count = 0;
  uint16_t s = cpu->S + kYieldFrame;
  for (int slot = g_recomp_stack_top - 1; slot >= 0 && count < kDepth; slot--) {
    uint16_t entry_s;
    uint8_t pushed;
    int tail;
    if (!cpu_entry_frame(slot, &entry_s, &pushed, &tail)) continue;
    if (entry_s > kTaskBase[task]) break; /* not on this task's stack */
    if (entry_s < s) continue;            /* already returned from */
    found[count++] = (Frame){s, entry_s, pushed, cpu_entry_frame_fn(slot)};
    if (!pushed) break;
    s = entry_s + pushed;
  }
  /* Routines further out may have been suspended by an earlier yield. */
  Frame *frames = s_frames[task];
  int *kept = &s_count[task];
  while (*kept && frames[*kept - 1].s < s) --*kept;
  while (count && *kept < kDepth) frames[(*kept)++] = found[--count];
}

/* The compiled code that can go on at pc with the current stack, if any. */
static bool FindFrame(CpuState *cpu, int task, uint32_t pc, Frame *out) {
  const Frame *frames = s_frames[task];
  int *count = &s_count[task];
  while (*count && frames[*count - 1].s < cpu->S) --*count;
  if (*count && frames[*count - 1].s == cpu->S) {
    *out = frames[*count - 1];
    out->code = cpu_aot_resume_variant(cpu, pc, out->code);
    if (out->code) return true;
  }
  if (cpu->S != kTaskBase[task]) return false;
  *out = (Frame){cpu->S, cpu->S, 0, cpu_aot_resume_fn(cpu, pc)};
  return out->code != NULL;
}

static void OnSchedulerJump(CpuState *cpu, uint32_t pc24) {
  (void)pc24;
  const uint8_t *target = cpu->ram + kTaskTarget;
  const int task = CurrentTask(cpu);
  Frame frame;
  if (task < 0 || !FindFrame(cpu, task, target[0] | target[1] << 8 | target[2] << 16, &frame))
    return;
  s_entering = true;
  s_under_stack[0] = cpu->ram[cpu->S];
  s_under_stack[1] = cpu->ram[cpu->S - 1];
  interp_bridge_pre_opcode_redirect(kSchedulerCall);
}

RecompReturn MilRunTasks(CpuState *cpu) {
  if (!s_entering) return interp_bridge_lle_yield_unwind(cpu, kScheduler);
  s_entering = false;
  /* Undo the borrowed JSR, and take as long as the jump it replaced. */
  cpu->ram[cpu->S + 1] = s_under_stack[1];
  cpu->ram[cpu->S + 2] = s_under_stack[0];
  cpu->S += 2;
  cpu_add_aot_master_cycles(cpu, kJumpMinusCall);
  const int task = CurrentTask(cpu);
  uint32_t pc = cpu->ram[kTaskTarget] | cpu->ram[kTaskTarget + 1] << 8 |
                cpu->ram[kTaskTarget + 2] << 16;
  Frame frame;
  while (!interp_bridge_lle_master_deadline_reached(cpu) && FindFrame(cpu, task, pc, &frame)) {
    cpu->PB = pc >> 16;
    const RecompReturn result =
        cpu_dispatch_resume_paired(cpu, pc, frame.entry_s, frame.pushed, frame.code);
    if (result != RECOMP_RETURN_NORMAL) return result;
    /* It returned: go on in its caller, whose address it just popped. */
    const uint8_t *back = cpu->ram + frame.entry_s + 1;
    pc = ((back[0] | back[1] << 8) + 1) & 0xFFFF;
    pc |= (uint32_t)(frame.pushed == 3 ? back[2] : cpu->PB) << 16;
  }
  cpu->PB = pc >> 16;
  return interp_bridge_lle_yield_unwind(cpu, pc);
}

/* The yield routines pop their own return address and switch stacks, so they
 * never return to the caller that reached them. Unwind the host frames and let
 * the interpreter run the real routine. */
RecompReturn MilTaskYield(CpuState *cpu) {
  Suspend(cpu);
  return interp_bridge_lle_yield_unwind(cpu, kTaskYield);
}

RecompReturn MilTaskYieldAndMakeSpace(CpuState *cpu) {
  Suspend(cpu);
  return interp_bridge_lle_yield_unwind(cpu, kYieldAndMakeSpace);
}

void MilTasks_Init(void) {
  interp_bridge_add_pre_opcode_hook(kSchedulerJump, OnSchedulerJump);
  interp_bridge_set_idle_poll(kFrameWait);
}

void MilTasks_Reset(void) {
  memset(s_count, 0, sizeof(s_count));
  s_entering = false;
}

void MilTasks_SaveRollback(void) {
  memcpy(s_saved.frames, s_frames, sizeof(s_frames));
  memcpy(s_saved.count, s_count, sizeof(s_count));
  s_saved.entering = s_entering;
  memcpy(s_saved.under_stack, s_under_stack, sizeof(s_under_stack));
}

void MilTasks_LoadRollback(void) {
  memcpy(s_frames, s_saved.frames, sizeof(s_frames));
  memcpy(s_count, s_saved.count, sizeof(s_count));
  s_entering = s_saved.entering;
  memcpy(s_under_stack, s_saved.under_stack, sizeof(s_under_stack));
}
