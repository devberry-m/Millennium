#include "patches/auto_walk.h"

#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/outdoors.h"
#include "game/places.h"
#include "mod_hook.h"
#include "patches/game_state.h"
#include "patches/tap.h"
#include "ui/box.h"

enum { kButton_Up = 0x0800, kButton_Down = 0x0400, kButton_Left = 0x0200, kButton_Right = 0x0100 };

static struct {
  bool on, has_goal;
  bool outdoors;       /* the goal is: a direction is one of eight then, and the pad's own */
  int goal_x, goal_y;
  int x, y, direction; /* where the party was last seen standing, and the way it was sent */
  int left;            /* steps to go when it last stood still */
  int held, away;      /* frames the button is down, and frames since the party stood still */
  int last_frame;
  uint16_t given;
  MilWalkEnd end;
} s_walk, s_walk_saved;

/* The next direction to the goal, 0 to 3 from north, or -1. */
static int Next(int x, int y) {
  static uint8_t way[1];
  s_walk.left = s_walk.outdoors ? MilOutdoors_Route(x, y, s_walk.goal_x, s_walk.goal_y, way, sizeof(way))
                                : MilPlaces_Route(x, y, s_walk.goal_x, s_walk.goal_y, way, sizeof(way));
  return s_walk.left > 0 ? way[0] : -1;
}

/* What happens on the last step, such as stairs that lead on, is what the player came for. */
static void End(MilWalkEnd end) {
  s_walk.on = false;
  s_walk.end = end == kMilWalkEnd_Interrupted && s_walk.left <= 1 ? kMilWalkEnd_Arrived : end;
  if (s_walk.end == kMilWalkEnd_Arrived) s_walk.has_goal = false;
}

bool MilWalk_Enabled(void) {
  return g_mil_config.auto_walk && MilConfig_IsWide() && g_mil_config.area_map != kMilAreaMap_Off;
}

bool MilWalk_Active(void) { return s_walk.on; }

void MilWalk_Forget(void) {
  memset(&s_walk, 0, sizeof(s_walk));
  s_walk.last_frame = -1;
}
void MilWalk_SaveRollback(void) { s_walk_saved = s_walk; }
void MilWalk_LoadRollback(void) { s_walk = s_walk_saved; }

MilWalkEnd MilWalk_TakeEnd(void) {
  const MilWalkEnd end = s_walk.end;
  s_walk.end = kMilWalkEnd_None;
  return end;
}

/* Where the party is on the map that the goal is on. */
static void Read(MilGameState *s) {
  enum { kLower = 128 };
  MilGameState_Read(s);
  if (s->outdoors) s->x = s->out_x % kLower, s->y = s->out_y;
}

bool MilWalk_Resume(void) {
  MilGameState s;
  Read(&s);
  if (!MilWalk_Enabled() || !s_walk.has_goal || !s.exploring || s.outdoors != s_walk.outdoors || Next(s.x, s.y) < 0) return false;
  s_walk.on = true, s_walk.end = kMilWalkEnd_None;
  s_walk.x = s.x, s_walk.y = s.y, s_walk.direction = -1, s_walk.held = s_walk.away = 0;
  return true;
}

bool MilWalk_Start(int x, int y) {
  if (!MilWalk_Enabled()) return false;
  MilGameState s;
  MilGameState_Read(&s);
  s_walk.has_goal = true, s_walk.outdoors = s.outdoors, s_walk.goal_x = x, s_walk.goal_y = y;
  return MilWalk_Resume();
}

static int Buttons(void) {
  enum { kLongestPause = 120, kLongestPress = 60 };
  static const int kPress[4] = {kButton_Up, kButton_Right, kButton_Down, kButton_Left};
  MilGameState s;
  Read(&s);
  if (s.outdoors != s_walk.outdoors) return End(kMilWalkEnd_Interrupted), 0; /* through a door */
  if (!MilGameState_Idle()) {
    s_walk.held = 0;
    /* A menu, a message or a fight: the game waits for the player, or takes longer than any step. */
    if (MilGameState_Wait() != kMilWait_Other || ++s_walk.away > kLongestPause) End(kMilWalkEnd_Interrupted);
    return 0;
  }
  s_walk.away = 0;
  if (s.x == s_walk.goal_x && s.y == s_walk.goal_y) return s_walk.left = 0, End(kMilWalkEnd_Arrived), 0;
  if (s.x != s_walk.x || s.y != s_walk.y) {
    const int *step = s_walk.direction < 0 ? NULL : kMilOutdoorsStep[s_walk.outdoors ? s_walk.direction : 2 * s_walk.direction];
    if (!step || s.x - s_walk.x != step[0] || s.y - s_walk.y != step[1])
      return End(kMilWalkEnd_Interrupted), 0;
    s_walk.x = s.x, s_walk.y = s.y, s_walk.held = 0;
  }
  const int direction = Next(s.x, s.y);
  if (direction < 0 || ++s_walk.held > kLongestPress) return End(kMilWalkEnd_NoWay), 0;
  s_walk.direction = direction;
  if (s_walk.outdoors) return kPress[direction / 2] | (direction & 1 ? kPress[(direction / 2 + 1) & 3] : 0);
  return kPress[(direction - s.facing) & 3]; /* ahead, to the right, around, to the left */
}

uint16_t MilWalk_Buttons(uint16_t pressed) {
  if (!MilWalk_Enabled()) s_walk.on = false; /* just switched off */
  if (!s_walk.on) return pressed;
  if (!pressed) return (uint16_t)Buttons();
  End(kMilWalkEnd_Player);
  return pressed;
}

/* $00:8272, with the buttons that are down in A. */
uint32 MilHook_ReadButtons(CpuState *cpu, uint32 pc24) {
  (void)pc24;
  if (s_walk.last_frame != snes_frame_counter) {
    s_walk.last_frame = snes_frame_counter;
    s_walk.given = MilTap_Buttons(MilWalk_Buttons(MilBox_Buttons(cpu->A)));
  }
  cpu->A = s_walk.given;
  return 0;
}
