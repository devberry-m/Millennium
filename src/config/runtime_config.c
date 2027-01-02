#include "config/runtime_config.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include "config/options.h"
#include "ui/controls.h"
#include "ui/script.h"

#define MIL_CONFIG_FILE "millennium.ini"
#define MIL_CONFIG_TEMP "millennium.ini.tmp"

/* What every option is without an entry in the file: the original. */
#define USUAL {.encounter_rate = 100, .magnetite_use = 100, .difficulty = 1, .damage_taken = 100, .damage_dealt = 100, \
               .experience = 100, .money = 100, .menu_sounds = 1}
MilRuntimeConfig g_mil_config = USUAL;
static bool s_new = true, s_early;
static struct { bool on; MilRuntimeConfig before; } s_held;

static const struct {
  const char *key;
  int *value;
  int maximum;
} kSettings[] = {
  {"Hud", &g_mil_config.hud, 1},
  {"HighContrast", &g_mil_config.high_contrast, 1},
  {"HdSprites", &g_mil_config.hd_sprites, 1},
  {"English", &g_mil_config.english, 1},
  {"Script", &g_mil_config.script, kMilScriptCount},
  {"EncounterRate", &g_mil_config.encounter_rate, 200},
  {"Fiends", &g_mil_config.fiends, 1},
  {"MagnetiteUse", &g_mil_config.magnetite_use, 200},
  {"Difficulty", &g_mil_config.difficulty, 3},
  {"DamageTaken", &g_mil_config.damage_taken, 200},
  {"DamageDealt", &g_mil_config.damage_dealt, 200},
  {"Experience", &g_mil_config.experience, 200},
  {"Money", &g_mil_config.money, 200},
  {"LevelCap", &g_mil_config.level_cap, 1},
  {"BattleItems", &g_mil_config.battle_items, 4},
  {"PartyDemons", &g_mil_config.party_demons, 3},
  {"Nuzlocke", &g_mil_config.nuzlocke, 1},
  {"RandomItems", &g_mil_config.randomizer, 2},
  {"RandomDemons", &g_mil_config.random_demons, 1},
  {"Seed", &g_mil_config.seed, 65535},
  {"Bugfixes", &g_mil_config.bugfixes, 1},
  {"FastSteps", &g_mil_config.fast_steps, 1},
  {"MessageSpeed", &g_mil_config.message_speed, 2},
  {"SortItems", &g_mil_config.sort_items, 1},
  {"StatPreview", &g_mil_config.stat_preview, 1},
  {"PadLayout", &g_mil_config.pad_layout, 1},
  {"TitleAfterSave", &g_mil_config.title_after_save, 1},
  {"LessFlashing", &g_mil_config.less_flashing, 1},
  {"ReadableFont", &g_mil_config.readable_font, 1},
  {"Speech", &g_mil_config.speech, 1},
  {"DiscordStatus", &g_mil_config.discord_status, 1},
  {"MenuSounds", &g_mil_config.menu_sounds, 1},
  {"Ruleset", &g_mil_config.preset, kMilPreset_Custom - 1},
  {"OwnRules", &g_mil_config.own_rules, 1},
  {"Remaster", &g_mil_config.remaster, kMilScreenMode_Count - 1},
  {"SecondScreen", &g_mil_config.second_screen, 1},
  {"Descriptions", &g_mil_config.descriptions, 1},
  {"AlignmentHints", &g_mil_config.alignment_hints, 3},
  {"AreaMap", &g_mil_config.area_map, 2},
  {"KeyHints", &g_mil_config.key_hints, 1},
  {"QuickHeal", &g_mil_config.quick_heal, 1},
  {"Compendium", &g_mil_config.compendium, 1},
  {"DemonOrder", &g_mil_config.demon_order, kMilOrderCount - 1},
  {"EnemyInfo", &g_mil_config.enemy_info, 2},
  {"DamageForecast", &g_mil_config.damage_forecast, 2},
  {"FusionResults", &g_mil_config.fusion_results, 2},
  {"TalkHints", &g_mil_config.talk_hints, 3},
  {"AutoWalk", &g_mil_config.auto_walk, 1},
  {"Journal", &g_mil_config.journal, 1},
};
#define SETTING_COUNT (sizeof(kSettings) / sizeof(kSettings[0]))

int *MilConfig_Find(const char *key) {
  for (size_t i = 0; i < SETTING_COUNT; i++)
    if (!strcmp(key, kSettings[i].key)) return kSettings[i].value;
  return NULL;
}

int MilConfig_Set(const char *key, int value) {
  for (size_t i = 0; i < SETTING_COUNT; i++) {
    if (strcmp(key, kSettings[i].key)) continue;
    const int maximum = kSettings[i].maximum;
    *kSettings[i].value = value < 0 ? 0 : value > maximum ? maximum : value;
    return 1;
  }
  return 0;
}

int MilConfig_Most(const char *key) {
  for (size_t i = 0; i < SETTING_COUNT; i++)
    if (!strcmp(key, kSettings[i].key)) return kSettings[i].maximum;
  return 0;
}

bool MilConfig_IsNew(void) { return s_new; }

/* The next line with a setting. Long lines, such as comments over 127 bytes, are drained to their newline. */
static bool NextSetting(FILE *f, char key[64], int *value) {
  char line[128];
  while (fgets(line, sizeof(line), f)) {
    const bool complete = strchr(line, '\n') != NULL;
    if (!complete) {
      int ch;
      while ((ch = fgetc(f)) != EOF && ch != '\n') {}
    }
    /* Some editors put a mark at the start of the file. */
    int used = 0;
    if (sscanf(!strncmp(line, "\xEF\xBB\xBF", 3) ? line + 3 : line, " %63[A-Za-z0-9] = %n", key, &used) != 1 || !used)
      continue;
    const char *number = strchr(line, '=') + 1;
    char *end;
    const long read = strtol(number, &end, 10);
    if (end == number) continue;
    *value = read < INT_MIN ? INT_MIN : read > INT_MAX ? INT_MAX : (int)read;
    return true;
  }
  return false;
}

/* RecompLauncher can write settings before the program has run once: only those the player changed, without a preset. */
static bool HasLauncher(void) {
  const char *value = getenv("RECOMPLAUNCHER");
  return value && *value && strcmp(value, "0");
}

void MilConfig_UseEarly(void) {
  FILE *f = s_early ? fopen(MIL_CONFIG_FILE, "r") : NULL;
  char key[64];
  int value;
  if (!f) return;
  while (NextSetting(f, key, &value))
    if (!MilConfig_Set(key, value)) MilControls_Restore(key, value);
  fclose(f);
}

void MilConfig_Load(void) {
  const int second_screen = g_mil_config.second_screen; /* a handheld that has two starts with it on */
  g_mil_config = (MilRuntimeConfig)USUAL;
  g_mil_config.second_screen = second_screen;
  FILE *f = fopen(MIL_CONFIG_FILE, "r");
  s_new = !f;
  if (!f) return;
  char key[64];
  int value, preset = kMilPreset_Original;
  bool has_ruleset = false, has_own = false, own_rules = false;
  while (NextSetting(f, key, &value)) {
    if (!strcmp(key, "Ruleset")) preset = value, has_ruleset = true;
    else if (!strcmp(key, "OwnRules")) own_rules = value != 0, has_own = true;
  }
  s_early = s_new = !has_ruleset && !has_own && HasLauncher();
  if (has_ruleset && !own_rules && preset >= 0 && preset < kMilPreset_Custom)
    MilPreset_Use((MilPreset)preset);
  rewind(f);
  while (NextSetting(f, key, &value))
    if (!MilConfig_Set(key, value)) MilControls_Restore(key, value);
  fclose(f);
}

static bool ReplaceConfigFile(const char *temp, const char *path) {
#ifdef _WIN32
  return MoveFileExA(temp, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
  return rename(temp, path) == 0;
#endif
}

static void ReportSaveFailure(void) {
  if (errno) fprintf(stderr, "[millennium] cannot write %s: %s\n", MIL_CONFIG_FILE, strerror(errno));
  else fprintf(stderr, "[millennium] cannot write %s\n", MIL_CONFIG_FILE);
}

/* The controls are the player's, whatever the other settings are held for. */
static void KeepControls(void) { s_held.before.pad_layout = g_mil_config.pad_layout; }

void MilConfig_Hold(bool on) {
  if (on == s_held.on) return;
  if (on) s_held.before = g_mil_config;
  else KeepControls(), g_mil_config = s_held.before;
  s_held.on = on;
}

static void Write(void) {
  errno = 0;
  FILE *f = fopen(MIL_CONFIG_TEMP, "w");
  if (!f) {
    ReportSaveFailure();
    return;
  }
  bool ok = fprintf(f, "# Millennium settings (0 = off, 1 = on; rates are percentages). "
                       "docs/FEATURES.md lists them all.\n") >= 0;
  for (size_t i = 0; ok && i < SETTING_COUNT; i++)
    ok = fprintf(f, "%s = %d\n", kSettings[i].key, *kSettings[i].value) >= 0;
  ok = ok && MilControls_Write(f);
  ok = ok && fflush(f) == 0 && !ferror(f);
  if (fclose(f) != 0) ok = false;
  if (!ok || !ReplaceConfigFile(MIL_CONFIG_TEMP, MIL_CONFIG_FILE)) {
    const int saved_errno = errno;
    remove(MIL_CONFIG_TEMP);
    errno = saved_errno;
    ReportSaveFailure();
  }
}

void MilConfig_Save(void) {
  if (!s_held.on) {
    Write();
    s_new = false;
    return;
  }
  if (s_new) return; /* there is no file yet, and a new player is still to be asked */
  const MilRuntimeConfig now = g_mil_config;
  KeepControls();
  g_mil_config = s_held.before;
  Write();
  g_mil_config = now;
}
