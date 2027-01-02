#include "config/options.h"

#include <stdio.h>
#include <string.h>

#include "config/runtime_config.h"
#include "game/difficulty.h"
#include "patches/run.h"
#include "script/file.h"
#include "ui/achievements.h"
#include "ui/controls.h"
#include "ui/script.h"
#include "ui/script_choice.h"
#include "ui/sign_in.h"

/* What has to be so for an option to matter. */
typedef enum Need { kNeed_Nothing, kNeed_Wide, kNeed_Original, kNeed_WideAndMap } Need;

enum { kMostValues = 5, kFree = -1 /* presets leave it alone */, kPercentStep = 25 };

struct MilOption {
  MilGroup group;
  const char *key;                 /* in millennium.ini */
  const char *label;
  int8_t rule[kMilPreset_Custom];
  Need need;
  const char *values[kMostValues]; /* none for percentages */
  const char *help[kMostValues];   /* one for all, or one for each value */
};

#define ALONE {kFree, kFree, kFree}
#define SWITCH {"Off", "On"}

static const char kInterfaceKey[] = "Remaster", kScriptKey[] = "Script", kNuzlockeKey[] = "Nuzlocke", kDifficultyKey[] = "Difficulty",
                  kCapKey[] = "LevelCap", kItemsKey[] = "RandomItems", kDemonsKey[] = "RandomDemons",
                  kLayoutKey[] = "PadLayout", kResetKey[] = "ResetControls",
                  kAccountKey[] = "Account", kFairKey[] = "OriginalRules";

static const MilOption kOptions[] = {
  {kMilGroup_Display, kInterfaceKey, "Interface", {0, 1, 1}, kNeed_Nothing,
   {"Classic UI (4:3)", "Modern UI", "Classic UI (Wide, framed)", "Classic UI (Wide)"},
   {"The picture and menus from 1994, in their original 4:3 shape.",
    "A new interface for wide windows. Your party's HP and MP stay on screen, and menus open beside the scene.",
    "The 1994 look on a wide window, with the scene in the middle, the commands beside it and the party below. "
    "Nothing is stretched.",
    "The 1994 menus and text on a wide window, over a scene that fills it. Nothing is stretched."}},
  {kMilGroup_Display, "SecondScreen", "Second screen", ALONE, kNeed_Wide, SWITCH,
   {"Shows the map, enemy info and menus on a second screen, so nothing covers the scene. On a computer, this opens a "
    "second window. You can click or tap it."}},
  {kMilGroup_Display, "HdSprites", "HD sprites", ALONE, kNeed_Original, SWITCH,
   {"Uses the 4x sprites in your hd/sprites folder. Millennium does not include any."}},

  {kMilGroup_Comfort, "MessageSpeed", "Message speed", {0, 1, 1}, kNeed_Nothing, {"Original", "Fast", "Fastest"},
   {"Text appears at the speed set in the game.",
    "Text appears instantly, menus open faster and battle messages advance sooner. Story scenes keep their timing.",
    "Like Fast, but battle messages advance as soon as possible, and there are no pauses in the middle of messages."}},
  {kMilGroup_Comfort, "FastSteps", "Faster walking", {0, 0, 1}, kNeed_Nothing, SWITCH,
   {"Walking and turning in dungeons take about a third less time."}},
  {kMilGroup_Comfort, "QuickHeal", "Quick healing", {0, 1, 1}, kNeed_Wide, SWITCH,
   {"Press {Heal} to heal the party with its own spells. They cost MP as usual."}},
  {kMilGroup_Comfort, "SortItems", "Auto-sort items", {0, 1, 1}, kNeed_Nothing, SWITCH,
   {"Keeps your items sorted by type."}},
  {kMilGroup_Comfort, "AreaMap", "Area map", {0, 2, 2}, kNeed_Nothing, {"Off", "Full map", "Full map and minimap"},
   {"No map.", "Press {Map} for a map of the walls, doors and shops you have discovered.",
    "Press {Map} for the full map. A minimap also stays in the corner while you explore. Press {Minimap} to hide it."}},
  {kMilGroup_Comfort, "Hud", "Status bar", {0, 0, 0}, kNeed_Original, SWITCH,
   {"Shows your location, the moon phase and your money below the picture. Press {StatusBar} to turn it on and off."}},
  {kMilGroup_Comfort, "Compendium", "Demonic Compendium", {0, 1, 1}, kNeed_Wide, SWITCH,
   {"A record of every demon you know: its picture, stats and skills, where it appears and how to fuse it. You cannot "
    "summon from it."}},
  {kMilGroup_Comfort, "Descriptions", "Descriptions", {0, 1, 1}, kNeed_Wide, SWITCH,
   {"Explains the selected item or spell."}},
  {kMilGroup_Comfort, "StatPreview", "Equipment preview", {0, 1, 1}, kNeed_Nothing, SWITCH,
   {"Shows how a weapon or a piece of armor would change your stats, also in shops."}},
  {kMilGroup_Comfort, "TitleAfterSave", "After saving", {0, 1, 1}, kNeed_Nothing, {"Original", "Title screen"},
   {"If you save and choose not to continue, the game tells you to turn off the power and stops there.",
    "If you save and choose not to continue, you return to the title screen."}},
  {kMilGroup_Comfort, "KeyHints", "Key hints", {0, 1, 1}, kNeed_Wide, SWITCH,
   {"Shows the extra keys at the bottom of the screen."}},
  {kMilGroup_Comfort, "MenuSounds", "Menu sounds", ALONE, kNeed_Nothing, SWITCH,
   {"Plays the game's own menu sounds in the settings, the database and the map."}},

  {kMilGroup_Intel, "EnemyInfo", "Enemy info", {0, 0, 1}, kNeed_Wide, {"Off", "Known", "All"},
   {"Shows only the enemy's name.",
    "Shows the level, HP, weaknesses and resistances of enemies you have beaten before or have had in your party.",
    "Shows the level, HP, weaknesses and resistances of every enemy, including bosses."}},
  {kMilGroup_Intel, "DamageForecast", "Damage forecast", {0, 0, 0}, kNeed_Wide, {"Off", "Known", "All"},
   {"Shows no forecast for your attacks.",
    "Shows the expected damage, hit chance and kills against enemies you know.",
    "Shows the expected damage, hit chance and kills against every enemy."}},
  {kMilGroup_Intel, "FusionResults", "Fusion results", {0, 1, 1}, kNeed_Wide, {"Off", "On", "Full details"},
   {"The original list. You see the result after choosing.",
    "Shows the result of each choice on its own page. Its resistances stay hidden until you know that demon.",
    "Shows the result of each choice on its own page, including its resistances."}},
  {kMilGroup_Intel, "TalkHints", "Negotiation hints", {0, 0, 0}, kNeed_Wide,
   {"Off", "Can join", "Known demons", "All demons"},
   {"No hints when you talk to demons.",
    "Shows whether a demon can join you and from which level.",
    "Shows whether a demon can join you. For demons you know, also shows where each answer leads and their chance to "
    "join.",
    "Shows whether a demon can join you, where each answer leads and its chance to join."}},
  {kMilGroup_Intel, "AlignmentHints", "Alignment hints", {0, 0, 2}, kNeed_Wide,
   {"Off", "Gauge", "Gauge and answers", "Exact amounts"},
   {"No hints about Law and Chaos.", "Shows a gauge from Law to Chaos and tells you when it moves.",
    "Shows the gauge and marks the answers that lead toward Law or Chaos.",
    "Shows the gauge and exactly how far each answer will move it."}},
  {kMilGroup_Intel, "Journal", "Quest log", {0, 0, 1}, kNeed_Wide, SWITCH,
   {"Shows what to do next and where to go, on its own page and on the maps."}},
  {kMilGroup_Intel, "AutoWalk", "Auto-walk", {0, 0, 1}, kNeed_WideAndMap, SWITCH,
   {"Select a discovered place on the map, and the party walks there."}},

  {kMilGroup_Challenge, kDifficultyKey, "Difficulty", ALONE, kNeed_Nothing, {"Easy", "Normal", "Hard", "Merciless"},
   {"Enemies deal about a third less damage and take more.",
    "Enemies have their original strength.",
    "Enemies deal more damage and take less, especially later in the story. Some choose their attacks and targets "
    "carefully, and bosses always do. Bosses can no longer be disabled forever. Rewards stay the same.",
    "Like Hard, but with stronger enemies. Every boss also has a new attack, and acts twice per round when badly hurt. "
    "Rewards stay the same."}},
  {kMilGroup_Challenge, kNuzlockeKey, "Nuzlocke run", ALONE, kNeed_Nothing, SWITCH,
   {"Your next new game will be a standard one. Turn this on first to play it by Nuzlocke rules.",
    "Only one demon can join you in each area, and demons that fall are gone for good. You cannot rewind or load save "
    "states. You can switch to a standard game at any time, but not back. If you lose a "
    "battle, you continue from your last save."}},
  {kMilGroup_Challenge, kItemsKey, "Random items", ALONE, kNeed_Nothing,
   {"Off", "Chests and drops", "Chests, drops and shops"},
   {"All items are where they were in 1994.",
    "Chests and demons hold different items in every playthrough. Key items and story items stay in place. You can "
    "change this at any time.",
    "Like Chests and drops, but shops also swap their goods. Everything that was for sale still is, somewhere."}},
  {kMilGroup_Challenge, kDemonsKey, "Random demons", ALONE, kNeed_Nothing, SWITCH,
   {"Demons in random battles swap places with others of a similar level, differently in every playthrough. You can "
    "still meet all of them somewhere. You can change this at any time."}},
  {kMilGroup_Challenge, kCapKey, "Level cap", ALONE, kNeed_Nothing, SWITCH,
   {"Characters at the level cap get no experience from battles. The cap is a little above the next bosses and rises "
    "with the story."}},
  {kMilGroup_Challenge, "BattleItems", "Battle item limit", ALONE, kNeed_Nothing,
   {"No limit", "5 items", "3 items", "1 item", "No items"},
   {"How many items your party can use in one battle. There is no limit outside of battle."}},
  {kMilGroup_Challenge, "PartyDemons", "Summon limit", ALONE, kNeed_Nothing,
   {"Original", "2 demons", "1 demon", "No demons"},
   {"You can have as many demons with you as there is room in the party.",
    "You can have two demons with you. Any extra ones stay until you return them.",
    "You can have one demon with you. Any extra ones stay until you return them.",
    "You cannot summon demons. Those already with you stay until you return them."}},

  {kMilGroup_Rules, "DamageTaken", "Damage taken", {100, 100, 100}, kNeed_Nothing, {NULL},
   {"How much damage your party takes, in addition to Difficulty. At 0%, every hit deals 1 damage."}},
  {kMilGroup_Rules, "DamageDealt", "Damage dealt", {100, 100, 100}, kNeed_Nothing, {NULL},
   {"How much damage your party deals, in addition to Difficulty. This includes bosses."}},
  {kMilGroup_Rules, "Experience", "Experience", {100, 100, 100}, kNeed_Nothing, {NULL},
   {"How much experience battles give. 100% is the original amount."}},
  {kMilGroup_Rules, "Money", "Money", {100, 100, 100}, kNeed_Nothing, {NULL},
   {"How much money battles give. 100% is the original amount."}},
  {kMilGroup_Rules, "EncounterRate", "Encounter rate", {100, 100, 100}, kNeed_Nothing, {NULL},
   {"How often random battles start. 100% is the original rate, and 0% turns them off. Story battles always happen."}},
  {kMilGroup_Rules, "Fiends", "Fiends", {0, 0, 0}, kNeed_Nothing, {"Original", "Always appear"},
   {"A few squares hide a Fiend, one of the rarest demons. The chance to meet it is 1 in 256 for each visit.",
    "A Fiend appears as soon as you step on one of its squares. As in the original, save at a terminal before you try the "
    "same or another square again."}},
  {kMilGroup_Rules, "MagnetiteUse", "Magnetite use", {100, 100, 100}, kNeed_Nothing, {NULL},
   {"How much Magnetite your demons use as you walk. 100% is the original amount."}},
  {kMilGroup_Rules, "Bugfixes", "Bug fixes", {0, 1, 1}, kNeed_Nothing, SWITCH,
   {"Keeps the bugs from 1994. Several spells work the wrong way round, armor does not resist what it should, too much "
    "Tarukaja makes blows do next to nothing, and pressing Y in a list can freeze a battle.",
    "Spells, items and armor do what they say, blows keep growing with Tarukaja, spells with a chance can miss, and Y "
    "no longer freezes a battle."}},

  {kMilGroup_Achievements, kAccountKey, "RetroAchievements", ALONE, kNeed_Nothing, {NULL},
   {"Sign in with your account to earn the achievements of retroachievements.org for the 1994 game, in casual mode. "
    "Millennium sends your password there once and does not keep it.",
    "The achievements of retroachievements.org for the 1994 game, in casual mode. Select this to sign out."}},
  {kMilGroup_Achievements, kFairKey, "Original rules", ALONE, kNeed_Nothing, {NULL},
   {"RetroAchievements only count while everything in Challenge and Rules is as it was in 1994. Screen, comfort, "
    "translation and controls are up to you.",
    "RetroAchievements only count while everything in Challenge and Rules is as it was in 1994. Select this to change "
    "back: "}},
#if defined(MILLENNIUM_DISCORD_APPLICATION) && !defined(__ANDROID__)
  {kMilGroup_Achievements, "DiscordStatus", "Discord status", ALONE, kNeed_Nothing, SWITCH,
   {"Shows your friends on Discord where you are, your level and the moon. Needs the Discord app on this computer."}},
#endif

  {kMilGroup_Controls, kLayoutKey, "Controller layout", ALONE, kNeed_Nothing, {"A confirms", "Super Famicom"},
   {"A or Cross confirms. B or Circle cancels.",
    "Buttons are placed as on a Super Famicom controller: B or Circle confirms, A or Cross cancels."}},
  {kMilGroup_Controls, kResetKey, "Reset to defaults", ALONE, kNeed_Nothing, {NULL},
   {"Restores the default key and button for everything below, and the controller layout. Presets do not change these."}},

  {kMilGroup_Accessibility, "LessFlashing", "Less flashing", ALONE, kNeed_Nothing, SWITCH,
   {"Softens full-screen flashes. The moon and the portraits stand still."}},
  {kMilGroup_Accessibility, "ReadableFont", "Readable font", ALONE, kNeed_Nothing, SWITCH,
   {"Uses larger letters that are easier to tell apart."}},
  {kMilGroup_Accessibility, "Speech", "Speech", ALONE, kNeed_Nothing, SWITCH, {"Reads menus and messages aloud."}},
  {kMilGroup_Accessibility, "HighContrast", "High contrast", ALONE, kNeed_Nothing, SWITCH,
   {"Shows white text on solid black panels."}},

  {kMilGroup_Language, kScriptKey, "Language", ALONE, kNeed_Nothing, {NULL}, {NULL}},
};
enum { kOptionCount = sizeof(kOptions) / sizeof(*kOptions) };

const char *MilOptions_GroupName(MilGroup group) {
  static const char *const kNames[kMilGroupCount] = {"Display", "Comfort", "Intel", "Challenge", "Rules",
                                                        "Achievements", "Controls", "Accessibility", "Language"};
  return kNames[group];
}

const MilOption *MilOptions_At(MilGroup group, int row) {
  for (int i = 0; i < kOptionCount; i++)
    if (kOptions[i].group == group && row-- == 0) return &kOptions[i];
  return NULL;
}

int MilOptions_Count(MilGroup group) {
  int count = 0;
  while (MilOptions_At(group, count)) count++;
  return count;
}

/* ---- One option ---- */

static bool IsScript(const MilOption *o) { return o->key == kScriptKey; }
/* Not settings, but something to do. */
static bool IsReset(const MilOption *o) { return o->key == kResetKey; }
static bool IsAccount(const MilOption *o) { return o->key == kAccountKey; }
static bool IsFair(const MilOption *o) { return o->key == kFairKey; }
static bool IsDeed(const MilOption *o) { return IsReset(o) || IsAccount(o) || IsFair(o); }
static bool IsPercent(const MilOption *o) { return !o->values[0] && !IsScript(o) && !IsDeed(o); }

static int Stored(const MilOption *o) {
  const int *value = MilConfig_Find(o->key);
  return value ? *value : 0;
}

/* In a game this one is about the run, at the title about the next one. */
static bool IsRun(const MilOption *o) { return o->key == kNuzlockeKey && MilRun_IsOn(); }

static int Now(const MilOption *o) {
  return IsScript(o) ? MilScriptChoice_Get() : IsRun(o) ? MilRun_IsNuzlocke() : Stored(o);
}

/* The classic interfaces are shown one after the other, although the modern one has the number between them in the INI
 * file. From a value to its place and back is the same way. */
static int Place(const MilOption *o, int value) {
  static const int kPlaces[] = {kMilScreenMode_Original, kMilScreenMode_ClassicScene, kMilScreenMode_ClassicFrame,
                                kMilScreenMode_Wide};
  return o->key == kInterfaceKey ? kPlaces[value] : value;
}

/* What a rule was in 1994. */
static int Original(const MilOption *o) {
  const int rule = o->rule[kMilPreset_Original];
  return rule != kFree ? rule : o->key == kDifficultyKey ? kMilDifficulty_Normal : 0;
}

static bool IsOtherRule(const MilOption *o) {
  return (o->group == kMilGroup_Challenge || o->group == kMilGroup_Rules) && Now(o) != Original(o);
}

int MilOptions_OtherRules(char *names, size_t size) {
  int count = 0;
  size_t used = 0;
  names[0] = 0;
  for (int i = 0; i < kOptionCount; i++) {
    if (!IsOtherRule(&kOptions[i])) continue;
    if (used < size) used += (size_t)snprintf(names + used, size - used, "%s%s", count ? ", " : "", kOptions[i].label);
    count++;
  }
  return count;
}

bool MilOptions_Easier(void) {
  const MilRuntimeConfig *c = &g_mil_config;
  return c->difficulty < kMilDifficulty_Normal || c->damage_taken < 100 || c->damage_dealt > 100 ||
         c->experience > 100 || c->money > 100 || c->encounter_rate < 100 || c->magnetite_use < 100 || c->fiends;
}

static void RestoreRules(void) {
  for (int i = 0; i < kOptionCount; i++)
    if (IsOtherRule(&kOptions[i])) MilConfig_Set(kOptions[i].key, Original(&kOptions[i]));
}

/* The value after one step, held to what there is. */
static int After(const MilOption *o, int by, bool around) {
  const char *names[kMilMaxChoices];
  const int now = Now(o);
  if (IsPercent(o)) {
    const int limit = MilConfig_Most(o->key);
    const int next = by > 0 ? (now / kPercentStep + 1) * kPercentStep
        : (now + kPercentStep - 1) / kPercentStep * kPercentStep - kPercentStep;
    return next > limit ? around ? 0 : limit : next < 0 ? around ? limit : 0 : next;
  }
  int count = 0;
  if (IsScript(o)) count = MilScriptChoice_List(names);
  else while (count < kMostValues && o->values[count]) count++;
  const int place = Place(o, now) + by;
  if (around) return Place(o, (place + count) % count);
  return place < 0 || place >= count ? now : Place(o, place);
}

const char *MilOption_Label(const MilOption *o) { return o->label; }

const char *MilOption_Value(const MilOption *o) {
  static char percent[24];
  if (IsAccount(o)) return MilAchievements_Account();
  if (IsFair(o)) {
    char names[8];
    const int others = MilOptions_OtherRules(names, sizeof(names));
    if (!others) return "In force";
    snprintf(percent, sizeof(percent), "%d changed", others);
    return percent;
  }
  if (IsReset(o)) {
    if (!MilControls_Changes()) return "Nothing changed";
    snprintf(percent, sizeof(percent), "%d changed", MilControls_Changes());
    return percent;
  }
  if (IsScript(o)) {
    const char *names[kMilMaxChoices];
    MilScriptChoice_List(names);
    return names[Now(o)];
  }
  if (!IsPercent(o)) return o->values[Now(o)];
  snprintf(percent, sizeof(percent), "%d%%", Now(o));
  return percent;
}

const char *MilOptions_Losses(void) {
  enum { kNames = 12 };
  static char text[512];
  int demons[kNames];
  const int lost = MilRun_IsNuzlocke() ? MilRun_Lost() : 0, named = MilRun_LostDemons(demons, kNames);
  if (!lost) return NULL;
  int used = snprintf(text, sizeof(text), "Demons lost in this run: %d. %s", lost, lost > named ? "Most recent: " : "");
  for (int i = 0; i < named && used < (int)sizeof(text); i++) {
    const char *name = MilScript_NameOf(kMilThing_Demon, demons[i]);
    used += snprintf(text + used, sizeof(text) - (size_t)used, "%s%s", i ? ", " : "", name ? name : "?");
  }
  if (used < (int)sizeof(text)) snprintf(text + used, sizeof(text) - (size_t)used, ".");
  return text;
}

static const char *HelpOf(const MilOption *o) {
  if (IsScript(o))
    return MilPlayerFile_Refused() ? MilPlayerFile_Refused()
           : "Play in Japanese or in Millennium's own English, which was translated by an AI. Press {Language} to switch "
             "between the two. More translations appear here once you add their files.";
  if (IsRun(o) && MilRun_IsNuzlocke() && MilRun_Lost()) {
    static char text[400];
    snprintf(text, sizeof(text), "%s Demons lost: %d.", o->help[1], MilRun_Lost());
    return text;
  }
  if (o->key == kCapKey && Now(o) && MilRun_IsOn()) {
    static char text[160];
    snprintf(text, sizeof(text), "%s Current cap: %d", o->help[0], MilDifficulty_LevelCap());
    return text;
  }
  if (IsAccount(o)) return o->help[MilAchievements_IsSignedIn()];
  if (IsFair(o)) {
    static char text[512];
    char names[256];
    if (!MilOptions_OtherRules(names, sizeof(names))) return o->help[0];
    snprintf(text, sizeof(text), "%s%s.", o->help[1], names);
    return text;
  }
  /* An option that is blocked still says what it would do. */
  const int now = Now(o), shown = MilOption_Blocked(o) && !now ? 1 : now;
  const char *help = o->help[1] ? o->help[shown] : o->help[0];
  if ((o->key == kItemsKey || o->key == kDemonsKey) && now && MilRun_IsOn() && MilRun_Number()) {
    static char text[320];
    snprintf(text, sizeof(text), "%s Seed: %d", help, MilRun_Number());
    return text;
  }
  return help;
}

const char *MilOption_Help(const MilOption *o) { return MilControls_Fill(HelpOf(o)); }

const char *MilOption_Blocked(const MilOption *o) {
  static const char kWide[] = "Modern UI only";
  if (IsRun(o) && !MilRun_IsNuzlocke()) {
    if (MilRun_WasNuzlocke()) return "This run has ended";
    if (!MilRun_AtStart()) return "New games only";
  }
  if (IsFair(o) && MilRun_IsNuzlocke()) return "Nuzlocke run";
  switch (o->need) {
    case kNeed_Wide: return MilConfig_IsWide() ? NULL : kWide;
    case kNeed_Original: return MilConfig_IsWide() ? "Classic UI only" : NULL;
    case kNeed_WideAndMap: return !MilConfig_IsWide() ? kWide
        : g_mil_config.area_map ? NULL : "Needs Area map";
    default: return NULL;
  }
}

bool MilOption_CanStep(const MilOption *o, int by) {
  return !IsDeed(o) && !MilOption_Blocked(o) && After(o, by, false) != Now(o);
}

bool MilOption_Step(const MilOption *o, int by, bool around) {
  if (MilOption_Blocked(o)) return false;
  if (IsDeed(o)) {
    char names[8];
    if (!around || (IsFair(o) && !MilOptions_OtherRules(names, sizeof(names)))) return false;
    if (IsReset(o)) MilControls_Reset();
    else if (IsFair(o)) RestoreRules();
    else if (MilAchievements_IsSignedIn()) MilAchievements_SignOut();
    else MilSignIn_Ask();
    return true;
  }
  const int now = Now(o), next = After(o, by, around);
  if (next == now) return false;
  if (IsScript(o)) MilScriptChoice_Set(next);
  else MilConfig_Set(o->key, next);
  if (o->key == kLayoutKey) MilControls_LayoutChanged();
  if (IsRun(o) && next) MilRun_BeginNuzlocke();
  else if (IsRun(o)) MilRun_EndNuzlocke();
  return true;
}

const char *MilOption_Question(const MilOption *o) {
  if (IsReset(o)) return MilControls_Changes() ? "Restore the default keys, buttons and controller layout?" : NULL;
  if (IsAccount(o)) return MilAchievements_IsSignedIn() ? "Sign out of RetroAchievements on this device?" : NULL;
  if (IsFair(o)) {
    static char text[320];
    char names[256];
    if (!MilOptions_OtherRules(names, sizeof(names))) return NULL;
    snprintf(text, sizeof(text), "Set these back to the original rules? %s.", names);
    return text;
  }
  return IsRun(o) && MilRun_IsNuzlocke()
      ? "Turn this Nuzlocke run into a standard game? This also changes its saves, and you cannot undo it." : NULL;
}

bool MilOption_IsOff(const MilOption *o) {
  if (IsAccount(o)) return !MilAchievements_IsSignedIn();
  if (IsFair(o)) {
    char names[8];
    return MilOptions_OtherRules(names, sizeof(names)) != 0;
  }
  if (o->key == kDifficultyKey) return Now(o) == kMilDifficulty_Normal;
  return !IsScript(o) && !IsPercent(o) && !Now(o);
}

bool MilOption_Changed(const MilOption *o) {
  const int rule = o->rule[MilPreset_Base()];
  return rule != kFree && Stored(o) != rule;
}

/* ---- Presets ---- */

const char *MilPreset_Name(MilPreset preset) {
  static const char *const kNames[kMilPresetCount] = {"Original", "Enhanced", "Experimental", "Custom"};
  return kNames[preset];
}

const char *MilPreset_About(MilPreset preset) {
  static const char *const kAbout[kMilPresetCount] = {
    "The game as it was in 1994.", "Quality of life and UI tweaks.", "Enhanced, plus new ideas to try out.",
    "Choose your own settings."};
  return kAbout[preset];
}

const char *MilPreset_Point(MilPreset preset, int line, bool chosen) {
  enum { kMost = 6 };
  static const char *const kPoints[kMilPresetCount][kMost + 1] = {
    {"Classic UI in 4:3", "All extras off"},
    {"Modern UI", "Faster messages", "Maps that fill in as you go", "Demonic Compendium",
     "Bug fixes"},
    {"Everything in Enhanced", "Weaknesses you discover", "Quest log and Auto-walk", "Faster walking",
     "Law and Chaos hints"},
    {"Opens the settings first", "Starts from Enhanced", "Change any setting"}};
  if (chosen && preset == kMilPreset_Custom && line == 1) {
    static char from[48];
    if (MilPreset_Changes()) return "Starts from your current settings";
    snprintf(from, sizeof(from), "Starts from %s", MilPreset_Name(MilPreset_Base()));
    return from;
  }
  return line < kMost ? kPoints[preset][line] : NULL;
}

void MilPreset_Use(MilPreset preset) {
  g_mil_config.own_rules = preset == kMilPreset_Custom;
  if (preset == kMilPreset_Custom) return;
  g_mil_config.preset = preset;
  for (int i = 0; i < kOptionCount; i++)
    if (kOptions[i].rule[preset] != kFree) MilConfig_Set(kOptions[i].key, kOptions[i].rule[preset]);
}

MilPreset MilPreset_Base(void) { return (MilPreset)g_mil_config.preset; }

int MilPreset_Changes(void) {
  int count = 0;
  for (int i = 0; i < kOptionCount; i++) count += MilOption_Changed(&kOptions[i]);
  return count;
}

MilPreset MilPreset_Now(void) {
  return g_mil_config.own_rules || MilPreset_Changes() ? kMilPreset_Custom : MilPreset_Base();
}
