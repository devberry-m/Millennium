#include "ui/script_choice.h"

#include "config/runtime_config.h"
#include "ui/script.h"

/* In the order of the menu, by the value of the setting. */
static const char *const kNames[kMilMaxChoices] = {
  "Japanese (original)", "English: Aeon Genesis", "English: A Friendly Irin", "English: Millennium (AI)"};

static bool IsThere(int setting) {
  return !setting || setting == kMilScriptCount || MilScript_Has((MilScript)setting);
}

int MilScriptChoice_List(const char *name[kMilMaxChoices]) {
  int count = 0;
  for (int i = 0; i < kMilMaxChoices; i++)
    if (IsThere(i)) name[count++] = kNames[i];
  return count;
}

int MilScriptChoice_Get(void) {
  if (!g_mil_config.english) return 0;
  const MilScript script = MilScript_ForSetting(g_mil_config.script);
  const int setting = script == kMilScript_Own ? kMilScriptCount : (int)script;
  int place = 0;
  for (int i = 0; i < setting; i++) place += IsThere(i);
  return place;
}

void MilScriptChoice_Set(int choice) {
  int setting = 0;
  while (setting < kMilScriptCount && (!IsThere(setting) || choice-- > 0)) setting++;
  g_mil_config.english = setting != 0;
  if (setting) g_mil_config.script = setting;
}

void MilScriptChoice_Apply(void) {
  const MilRuntimeConfig *c = &g_mil_config;
  if (c->english || c->speech) MilScript_Use(MilScript_ForSetting(c->script));

}
