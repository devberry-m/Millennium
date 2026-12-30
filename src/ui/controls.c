#include "ui/controls.h"

#include <stdlib.h>
#include <string.h>

#include "common/launcher_ini.h"
#include "config.h"
#include "config/runtime_config.h"
#include "desktop/host_main.h"
#include "keybinds.h"
#include "sdl_compat.h"
#include "ui/menu_pad.h"

enum { kPlay = 1, kPages = 2, kAlways = kPlay | kPages }; /* where it does something */
typedef enum Kind { kGame, kOwn, kHost } Kind;

#define BUTTON(b) (SDL_CONTROLLER_BUTTON_##b + 1)
#define SELECT(b) (BUTTON(b) | kMilButton_WithSelect)
#define KEY(k) SDL_SCANCODE_##k

typedef struct Row {
  const char *name;    /* in millennium.ini, before "Key" or "Button", and in texts */
  const char *heading;
  const char *label, *help;
  uint8_t kind, where;
  uint16_t command;    /* of the host */
  uint16_t first[kMilDeviceCount]; /* as it was at first */
} Row;

static const char kWalkHelp[] = "Walks, turns and moves the cursor. On a controller, the left stick works as well.",
                  kHoldHelp[] = "The game runs faster while you hold this. Music keeps its tempo.",
                  kToggleHelp[] = "Press once for this speed and again for normal speed. Music keeps its tempo.";

#define SLOT(kind, n, k, held) \
  {#kind "State" #n, NULL, #kind " state " #n, NULL, kHost, kPlay, kKeys_##kind + n - 1, {KEY(k) | (held), 0}}
#define SLOTS(kind, held) \
  SLOT(kind, 1, F1, held), SLOT(kind, 2, F2, held), SLOT(kind, 3, F3, held), SLOT(kind, 4, F4, held), \
  SLOT(kind, 5, F5, held), SLOT(kind, 6, F6, held), SLOT(kind, 7, F7, held), SLOT(kind, 8, F8, held), \
  SLOT(kind, 9, F9, held), SLOT(kind, 10, F10, held)

static const Row kRows[kMilActionCount] = {
  /* The commands of these are the places in the line "Controls" of config.ini. */
  {"Up", "Game buttons", "Up", kWalkHelp, kGame, kAlways, 0,
   {KEY(UP), BUTTON(DPAD_UP)}},
  {"Down", NULL, "Down", kWalkHelp, kGame, kAlways, 1,
   {KEY(DOWN), BUTTON(DPAD_DOWN)}},
  {"Left", NULL, "Left", kWalkHelp, kGame, kAlways, 2,
   {KEY(LEFT), BUTTON(DPAD_LEFT)}},
  {"Right", NULL, "Right", kWalkHelp, kGame, kAlways, 3,
   {KEY(RIGHT), BUTTON(DPAD_RIGHT)}},
  {"Confirm", NULL, "Confirm (A)", "The A button of the Super Famicom. Confirms, talks and opens the menu.", kGame,
   kAlways, 6, {KEY(X), BUTTON(A)}},
  {"Cancel", NULL, "Cancel (B)", "The B button of the Super Famicom. Goes back.", kGame, kAlways, 7,
   {KEY(Z), BUTTON(B)}},
  {"X", NULL, "X", "The X button of the Super Famicom.", kGame, kPlay, 8, {KEY(S), BUTTON(Y)}},
  {"Y", NULL, "Y", "The Y button of the Super Famicom.", kGame, kPlay, 9, {KEY(A), BUTTON(X)}},
  {"L", NULL, "L", "The L button of the Super Famicom. Turns to the previous character or page.", kGame, kPlay, 10,
   {KEY(C), BUTTON(LEFTSHOULDER)}},
  {"R", NULL, "R", "The R button of the Super Famicom. Turns to the next character or page.", kGame, kPlay, 11,
   {KEY(V), BUTTON(RIGHTSHOULDER)}},
  {"Start", NULL, "Start", "The Start button of the Super Famicom.", kGame, kPlay, 5, {KEY(RETURN), BUTTON(START)}},
  {"Select", NULL, "Select", "The Select button of the Super Famicom. On a controller, Select can also be held "
   "together with another button.", kGame, kPlay, 4, {KEY(RSHIFT), BUTTON(BACK)}},

  {"SpeedHold15", "Speed", "Hold for 1.5x speed", kHoldHelp, kOwn, kPlay, 0, {0, 0}},
  {"SpeedHold", NULL, "Hold for 2x speed", kHoldHelp, kOwn, kPlay, 0, {0, 0}},
  {"SpeedHold3", NULL, "Hold for 3x speed", kHoldHelp, kOwn, kPlay, 0, {0, 0}},
  {"SpeedToggle15", NULL, "Toggle 1.5x speed", kToggleHelp, kOwn, kPlay, 0, {0, 0}},
  {"SpeedToggle", NULL, "Toggle 2x speed", kToggleHelp, kOwn, kPlay, 0, {0, 0}},
  {"SpeedToggle3", NULL, "Toggle 3x speed", kToggleHelp, kOwn, kPlay, 0, {0, 0}},
  {"FastForward", NULL, "Hold to fast-forward", "Runs the game as fast as your computer can while you hold it.", kHost,
   kPlay, kKeys_Turbo, {KEY(TAB), 0}},

  {"Settings", "Shortcuts", "Settings", "Opens and closes the settings. This always has a key and a button. The Guide "
   "button works as well.", kOwn, kAlways, 0, {KEY(ESCAPE), BUTTON(RIGHTSTICK)}},
  {"Database", NULL, "Database", "Opens and closes the database. Modern UI only.", kOwn, kAlways, 0,
   {KEY(B), kMilButton_RightTrigger}},
  {"Map", NULL, "Map", "Opens and closes the map. Needs Area map.", kOwn, kAlways, 0,
   {KEY(N), kMilButton_LeftTrigger}},
  {"Minimap", NULL, "Show minimap", "Shows or hides the minimap. Needs Area map.", kOwn, kPlay, 0, {KEY(M), 0}},
  {"Heal", NULL, "Quick heal", "Heals the party with its own spells. Needs Quick healing.", kOwn, kPlay, 0,
   {KEY(D), BUTTON(LEFTSTICK)}},
  {"Walk", NULL, "Resume auto-walk", "Goes on to the place you last chose on the map. Needs Auto-walk.", kOwn, kPlay, 0,
   {KEY(G), 0}},
  {"Language", NULL, "Switch language", "Switches between Japanese and the translation.", kOwn, kPlay, 0, {KEY(T), 0}},
  {"StatusBar", NULL, "Show status bar", "Shows or hides the status bar. Classic UI only.",
   kOwn, kPlay, 0, {KEY(H), 0}},
  {"Screenshot", NULL, "Screenshot", "Saves a picture in the captures folder.", kOwn, kAlways, 0,
   {KEY(I), SELECT(LEFTSHOULDER)}},
  {"Video", NULL, "Record video", "Starts and stops a video in the captures folder. Needs ffmpeg.", kOwn, kAlways, 0,
   {KEY(O), SELECT(LEFTSTICK)}},

  {"PreviousPage", "Settings and database", "Previous tab", "Turns to the previous tab, marker on the map or "
   "character on the status page.", kOwn, kPages, 0, {KEY(Q), BUTTON(LEFTSHOULDER)}},
  {"NextPage", NULL, "Next tab", "Turns to the next tab, marker on the map or character on the status "
   "page.", kOwn, kPages, 0,
   {KEY(E), BUTTON(RIGHTSHOULDER)}},

  {"SaveStates", "System", "Save state menu", "Opens the save states.", kHost, kPlay, kKeys_SaveStateMenu,
   {KEY(F11), SELECT(RIGHTSHOULDER)}},
  {"Rewind", NULL, "Rewind", "Goes back by up to six seconds.", kHost, kPlay, kKeys_Rewind,
   {KEY(F12), SELECT(RIGHTSTICK)}},
  {"Pause", NULL, "Pause", "Stops the game until you press it again.", kHost, kPlay, kKeys_PauseDimmed, {KEY(P), 0}},
  {"Fullscreen", NULL, "Fullscreen", "Switches between a window and the whole screen.", kHost, kAlways,
   kKeys_Fullscreen, {KEY(RETURN) | kMilKey_Alt, 0}},
  {"VolumeUp", NULL, "Volume up", "Makes the game louder.", kHost, kPlay, kKeys_VolumeUp, {KEY(KP_PLUS), 0}},
  {"VolumeDown", NULL, "Volume down", "Makes the game quieter.", kHost, kPlay, kKeys_VolumeDown, {KEY(KP_MINUS), 0}},
  {"ShowFps", NULL, "Show FPS", "Shows how many pictures per second you see.", kHost, kPlay, kKeys_DisplayPerf,
   {KEY(F), 0}},
  {"Restart", NULL, "Restart game", "Goes back to the title screen at once. What you have not saved is lost.", kHost,
   kPlay, kKeys_Reset, {KEY(R) | kMilKey_Ctrl, 0}},
  {"WindowBigger", NULL, "Larger window", "Makes the window larger.", kHost, kPlay, kKeys_WindowBigger,
   {KEY(UP) | kMilKey_Ctrl, 0}},
  {"WindowSmaller", NULL, "Smaller window", "Makes the window smaller.", kHost, kPlay, kKeys_WindowSmaller,
   {KEY(DOWN) | kMilKey_Ctrl, 0}},
  SLOTS(Load, 0),
  SLOTS(Save, kMilKey_Shift),

  {"PrintScreen", NULL, NULL, NULL, kHost, kAlways, kKeys_Screenshot, {KEY(PRINTSCREEN), 0}},
  {"PausePlain", NULL, NULL, NULL, kHost, kPlay, kKeys_Pause, {KEY(P) | kMilKey_Shift, 0}},
  {"Renderer", NULL, NULL, NULL, kHost, kPlay, kKeys_ToggleRenderer, {KEY(R), 0}},
  {"Widescreen", NULL, NULL, NULL, kHost, kPlay, kKeys_ToggleWidescreen, {KEY(W) | kMilKey_Alt, 0}},
};

static int s_now[kMilActionCount][kMilDeviceCount];
static int s_kept[kMilActionCount][kMilDeviceCount]; /* what millennium.ini has and 1, or 0 for as it was at first */
static bool s_read;

/* ---- As it was at first ---- */

/* Letters are meant by what is printed on them, which on some keyboards are other places than on an American one. */
int MilControls_First(MilAction action, MilDevice device) {
  const int first = kRows[action].first[device], key = first & kMilKey_Plain;
  if (device == kMilDevice_Controller || kRows[action].kind == kGame || key < SDL_SCANCODE_A || key > SDL_SCANCODE_Z)
    return first;
  const int here = (int)snesrecomp_sdl_scancode_from_key((SDL_Keycode)('a' + key - SDL_SCANCODE_A));
  return here > 0 ? here | (first & ~kMilKey_Plain) : first;
}

static bool KeptInOurFile(MilAction action, MilDevice device) {
  return kRows[action].kind == kOwn || (kRows[action].kind == kHost && device == kMilDevice_Controller);
}

/* ---- Names ---- */

static SDL_Keycode CodeOf(int key) {
#if SNESRECOMP_SDL3
  return SDL_GetKeyFromScancode((SDL_Scancode)(key & kMilKey_Plain), SDL_KMOD_NONE, false);
#else
  return SDL_GetKeyFromScancode((SDL_Scancode)(key & kMilKey_Plain));
#endif
}

/* config.ini ends a line at the first of these and a name at the second. The host takes the last two, with Shift, for
 * the keys that it once had for the volume. */
static const struct { char name[8]; int code; } kNamed[] = {
  {"Hash", '#'}, {"Comma", ','}, {"Equals", '='}, {"Minus", '-'}};

int MilControls_KeyNamed(const char *name) {
  for (size_t i = 0; i < sizeof(kNamed) / sizeof(*kNamed); i++)
    if (!SDL_strcasecmp(name, kNamed[i].name)) return kNamed[i].code;
  return SDLK_UNKNOWN;
}

static const char *Held(int key, const char *plus, char *out, size_t size) {
  out[0] = '\0';
  if (key & kMilKey_Ctrl) snprintf(out, size, "Ctrl%s", plus);
  if (key & kMilKey_Alt) snprintf(out + strlen(out), size - strlen(out), "Alt%s", plus);
  if (key & kMilKey_Shift) snprintf(out + strlen(out), size - strlen(out), "Shift%s", plus);
  return out;
}

/* As config.ini has it. False if the host could not read it back. */
static bool HostName(int key, char *out, size_t size) {
  char held[32];
  const SDL_Keycode code = CodeOf(key);
  const char *name = SDL_GetKeyName(code);
  for (size_t i = 0; i < sizeof(kNamed) / sizeof(*kNamed); i++) if (code == kNamed[i].code) name = kNamed[i].name;
  if (!key) name = "None";
  else if (!name || !name[0] || code & ~(SDL_Keycode)(SDLK_SCANCODE_MASK | 0x1FF) ||
           (SDL_GetKeyFromName(name) != code && MilControls_KeyNamed(name) != (int)code)) return false;
  snprintf(out, size, "%s%s", Held(key, "+", held, sizeof(held)), name);
  return true;
}

const char *MilControls_NameOf(MilDevice device, int value) {
  enum { kAtATime = 4 };
  static char text[kAtATime][64];
  static int at;
  char held[32];
  if (device == kMilDevice_Controller) return MilMenuPad_NameOf(value);
  const int plain = value & kMilKey_Plain;
  char *out = text[at++ % kAtATime];
  if (plain >= SDL_SCANCODE_COUNT) { /* the launcher takes these too */
    snprintf(out, sizeof(text[0]), "Mouse %d", plain - SDL_SCANCODE_COUNT);
    return out;
  }
  /* Some are better known by another name, or would look like something to do. */
  static const struct { uint16_t key; char name[16]; } kKnown[] = {
    {KEY(ESCAPE), "Esc"}, {KEY(RETURN), "Enter"}, {KEY(UP), "Up arrow"}, {KEY(DOWN), "Down arrow"},
    {KEY(LEFT), "Left arrow"}, {KEY(RIGHT), "Right arrow"}, {KEY(PRINTSCREEN), "Print Screen"}};
  const char *name = SDL_GetKeyName(CodeOf(value));
  if (!name || !name[0]) name = SDL_GetScancodeName((SDL_Scancode)plain);
  for (size_t i = 0; i < sizeof(kKnown) / sizeof(*kKnown); i++) if (plain == kKnown[i].key) name = kKnown[i].name;
  snprintf(out, sizeof(text[0]), "%s%s", Held(value, " + ", held, sizeof(held)),
           name && name[0] ? name : "Unnamed key");
  return out;
}

const char *MilControls_Name(MilAction action) {
  const MilDevice device = MilMenuPad_IsThere() ? kMilDevice_Controller : kMilDevice_Keyboard;
  const int value = MilControls_Get(action, device);
  return value ? MilControls_NameOf(device, value) : NULL;
}

const char *MilControls_Say(MilAction action) {
  static char text[64];
  const char *name = MilControls_Name(action);
  if (name) return name;
  for (int device = 0; device < kMilDeviceCount; device++)
    if (MilControls_Get(action, (MilDevice)device))
      return MilControls_NameOf((MilDevice)device, MilControls_Get(action, (MilDevice)device));
  snprintf(text, sizeof(text), "the %s key", kRows[action].label);
  return text;
}

const char *MilControls_OnPage(MilAction action) {
  if (!MilMenuPad_IsThere() && action == kMilAction_Confirm) return "Enter";
  if (!MilMenuPad_IsThere() && action == kMilAction_Cancel) return "Esc";
  const char *name = MilControls_Name(action);
  if (name || !MilMenuPad_IsThere()) return name ? name : "";
  const int usual = kRows[action].first[kMilDevice_Controller];
  return MilControls_ForButton(usual, true) == action ? MilMenuPad_NameOf(usual) : "";
}

const char *MilControls_Turning(void) {
  static char text[80];
  const char *previous = MilControls_OnPage(kMilAction_Previous), *next = MilControls_OnPage(kMilAction_Next);
  snprintf(text, sizeof(text), "%s%s%s", previous, *previous && *next ? ", " : "", next);
  return text;
}

static MilAction Named(const char *name, size_t length) {
  for (int a = 0; a < kMilActionCount; a++)
    if (strlen(kRows[a].name) == length && !strncmp(kRows[a].name, name, length)) return (MilAction)a;
  return kMilAction_None;
}

const char *MilControls_Fill(const char *text) {
  static char out[640];
  size_t used = 0;
  if (!text || !strchr(text, '{')) return text;
  while (*text && used + 1 < sizeof(out)) {
    const char *end = *text == '{' ? strchr(text, '}') : NULL;
    const MilAction action = end ? Named(text + 1, (size_t)(end - text - 1)) : kMilAction_None;
    if (action == kMilAction_None) {
      out[used++] = *text++;
      continue;
    }
    const int more = snprintf(out + used, sizeof(out) - used, "%s", MilControls_Say(action));
    used = used + (size_t)more < sizeof(out) ? used + (size_t)more : sizeof(out) - 1;
    text = end + 1;
  }
  out[used] = '\0';
  return out;
}

/* ---- What does what ---- */

int MilControls_Get(MilAction action, MilDevice device) {
  if (!s_read) MilControls_Read();
  return action > kMilAction_None && action < kMilActionCount ? s_now[action][device] : 0;
}

bool MilControls_IsGame(MilAction action) {
  return action > kMilAction_None && action < kMilActionCount && kRows[action].kind == kGame;
}

bool MilControls_IsHold(MilAction action) {
  return (action >= kMilAction_Hold15 && action <= kMilAction_Hold3) || action == kMilAction_FastForward;
}

int MilControls_HostCommand(MilAction action) {
  return action > kMilAction_None && action < kMilActionCount && kRows[action].kind == kHost
      ? kRows[action].command : 0;
}

bool MilControls_IsModifier(int key) {
  return (key & kMilKey_Plain) >= SDL_SCANCODE_LCTRL && (key & kMilKey_Plain) <= SDL_SCANCODE_RGUI;
}

static int HeldNow(int mod) {
  return (mod & KMOD_SHIFT ? kMilKey_Shift : 0) | (mod & KMOD_CTRL ? kMilKey_Ctrl : 0) |
      (mod & KMOD_ALT ? kMilKey_Alt : 0);
}

int MilControls_KeyOf(const union SDL_Event *event) {
#if SNESRECOMP_SDL3
  int key = (int)event->key.scancode;
#else
  int key = (int)event->key.keysym.scancode;
#endif
  const int mod = (int)SNESRECOMP_SDL_EVENT_MOD(*event);
  if (key <= 0) key = (int)snesrecomp_sdl_scancode_from_key(SNESRECOMP_SDL_EVENT_KEY(*event));
  if (key <= 0 || key >= SDL_SCANCODE_COUNT) return 0;
  if (MilControls_IsModifier(key)) return key;
  return mod & KMOD_GUI ? 0 : key | HeldNow(mod);
}

/* The game's own buttons come first, then ours, then what the host does. */
static MilAction Find(MilDevice device, int value, int where) {
  static const Kind kOrder[] = {kGame, kOwn, kHost};
  if (!s_read) MilControls_Read();
  for (int k = 0; value && k < 3; k++)
    for (int a = 0; a < kMilActionCount; a++)
      if (kRows[a].kind == kOrder[k] && s_now[a][device] == value && kRows[a].where & where) return (MilAction)a;
  return kMilAction_None;
}

/* These always work in the settings and on the pages, so that nobody is locked out. */
static MilAction Fixed(int key) {
  switch (key) {
    case KEY(UP): return kMilAction_Up;
    case KEY(DOWN): return kMilAction_Down;
    case KEY(LEFT): return kMilAction_Left;
    case KEY(RIGHT): return kMilAction_Right;
    case KEY(RETURN): case KEY(KP_ENTER): case KEY(SPACE): return kMilAction_Confirm;
    case KEY(ESCAPE): return kMilAction_Cancel;
    default: return kMilAction_None;
  }
}

MilAction MilControls_ForKey(int key, bool pages) {
  const MilAction fixed = pages ? Fixed(key & ~kMilKey_Shift) : kMilAction_None;
  if (fixed != kMilAction_None) return fixed;
  const MilAction action = Find(kMilDevice_Keyboard, key, pages ? kPages : kPlay);
  /* Shift does not matter where it has no meaning of its own. */
  return action == kMilAction_None && key & kMilKey_Shift
      ? Find(kMilDevice_Keyboard, key & ~kMilKey_Shift, pages ? kPages : kPlay) : action;
}

MilAction MilControls_ForButton(int button, bool pages) {
  const int plain = button & ~kMilButton_WithSelect;
  if (plain == BUTTON(GUIDE)) return kMilAction_Settings;
  MilAction action = Find(kMilDevice_Controller, button, pages ? kPages : kPlay);
  if (action == kMilAction_None) action = Find(kMilDevice_Controller, plain, pages ? kPages : kPlay);
  if (action != kMilAction_None) return action;
  switch (plain) {
    case BUTTON(MISC1): return kMilAction_Screenshot; /* "Share" on many controllers */
    case BUTTON(DPAD_UP): return pages ? kMilAction_Up : action;
    case BUTTON(DPAD_DOWN): return pages ? kMilAction_Down : action;
    case BUTTON(DPAD_LEFT): return pages ? kMilAction_Left : action;
    case BUTTON(DPAD_RIGHT): return pages ? kMilAction_Right : action;
    case BUTTON(A): return pages ? kMilAction_Confirm : action;
    case BUTTON(B): return pages ? kMilAction_Cancel : action;
    default: return action;
  }
}

MilAction MilControls_ForTouch(int button, bool pages) {
  const int plain = button & ~kMilButton_WithSelect;
  if (plain == BUTTON(GUIDE)) return kMilAction_Settings;
  for (int held = button; ; held = plain) {
    for (int a = 0; a < kMilActionCount; a++)
      if (kRows[a].first[kMilDevice_Controller] == held && kRows[a].where & (pages ? kPages : kPlay))
        return (MilAction)a;
    if (held == plain) return kMilAction_None;
  }
}

bool MilControls_KeyIsDown(MilAction action) {
  const int key = MilControls_Get(action, kMilDevice_Keyboard), plain = key & kMilKey_Plain;
  int count = 0;
  const uint8_t *keys = (const uint8_t *)SDL_GetKeyboardState(&count); /* bool in SDL 3 */
  return plain && plain < count && keys[plain] && !(key & ~kMilKey_Plain & ~HeldNow((int)SDL_GetModState()));
}

/* ---- Files ---- */

static const uint8_t kKeybind[] = {8, 9, 10, 11, 0, 1, 2, 3, 4, 5, 6, 7}; /* the order of keybinds.h */
static bool s_keys_new, s_pad_new, s_line_new[kMilActionCount];

static bool Overlap(MilAction a, MilAction b) { return (kRows[a].where & kRows[b].where) != 0; }

/* Another action that has this too, where both could be meant. */
static MilAction Rival(MilAction action, MilDevice device, int value, MilAction after) {
  for (int a = after + 1; value && a < kMilActionCount; a++)
    if (a != (int)action && s_now[a][device] == value && Overlap(action, (MilAction)a)) return (MilAction)a;
  return kMilAction_None;
}

/* The settings can always be opened, on a controller without a Guide button as well. */
static void KeepSettings(void) {
  static const uint16_t kButtons[] = {BUTTON(RIGHTSTICK), SELECT(START), SELECT(X), SELECT(Y), SELECT(A), SELECT(B)};
  const MilAction it = kMilAction_Settings;
  if (!s_now[it][kMilDevice_Keyboard]) s_now[it][kMilDevice_Keyboard] = KEY(ESCAPE);
  /* The launcher and the files let Esc be chosen for something else too. */
  if (s_now[it][kMilDevice_Keyboard] == KEY(ESCAPE))
    for (int a = 0; a < kMilActionCount; a++)
      if (a != it && s_now[a][kMilDevice_Keyboard] == KEY(ESCAPE)) s_now[a][kMilDevice_Keyboard] = 0;
  for (size_t i = 0; !s_now[it][kMilDevice_Controller] && i < sizeof(kButtons) / sizeof(*kButtons); i++)
    if (Rival(it, kMilDevice_Controller, kButtons[i], kMilAction_None) == kMilAction_None)
      s_now[it][kMilDevice_Controller] = kButtons[i];
}

static void ReadKeys(void) {
  for (int a = 0; a < kMilActionCount; a++) {
    if (kRows[a].kind == kGame) s_now[a][0] = (int)keybinds_get_button(1, kKeybind[a]);
    else if (kRows[a].kind == kHost) s_now[a][0] = 0;
  }
  for (int held = 0; held < 8; held++)
    for (int key = 1; key < SDL_SCANCODE_COUNT; key++) {
      const SDL_Keycode code = CodeOf(key);
      const int mod = (held & 1 ? KMOD_LSHIFT : 0) | (held & 2 ? KMOD_LCTRL : 0) | (held & 4 ? KMOD_LALT : 0);
      const int command = code && !(held && MilControls_IsModifier(key))
          ? FindCmdForSdlKey(code, (SDL_Keymod)mod) : 0;
      for (int a = 0; command && a < kMilActionCount; a++)
        if (kRows[a].kind == kHost && kRows[a].command == command && !s_now[a][0]) s_now[a][0] = key | HeldNow(mod);
    }
}

static void ReadButtons(void) {
  for (int a = 0; kRows[a].kind == kGame; a++) {
    s_now[a][1] = 0;
    for (int button = kMilButton_RightTrigger; button > 0; button--)
      if (MilMenuPad_HostCommand(button) == kKeys_Controls + kRows[a].command) s_now[a][1] = button;
  }
}

void MilControls_Read(void) {
  s_read = true;
  ReadKeys();
  ReadButtons();
  for (int a = 0; a < kMilActionCount; a++)
    for (int d = 0; d < kMilDeviceCount; d++)
      if (KeptInOurFile((MilAction)a, (MilDevice)d))
        s_now[a][d] = s_kept[a][d] ? s_kept[a][d] - 1 : MilControls_First((MilAction)a, (MilDevice)d);
  /* The settings leave nothing in the files that has two uses. If something has, then a choice comes before what only was
   * there at first, and of two choices the one made elsewhere, as in the launcher, is newer. The game's own come before
   * all others. */
  for (int a = 0; a < kMilActionCount; a++)
    for (int d = 0; d < kMilDeviceCount; d++) {
      const MilAction it = (MilAction)a;
      const MilDevice device = (MilDevice)d;
      if (!KeptInOurFile(it, device)) continue;
      MilAction rival = Rival(it, device, s_now[a][d], kMilAction_None);
      for (; rival != kMilAction_None && s_kept[a][d]; rival = Rival(it, device, s_now[a][d], rival)) {
        if (KeptInOurFile(rival, device)) continue;
        if (kRows[rival].kind == kGame || MilControls_IsChanged(rival, device)) break;
        s_now[rival][d] = 0, s_line_new[rival] = true;
      }
      if (rival != kMilAction_None ||
          (device == kMilDevice_Controller && MilMenuPad_HostCommand(s_now[a][d]) > kKeys_Controls_Last))
        s_now[a][d] = 0;
    }
  KeepSettings();
}

bool MilControls_Restore(const char *name, int value) {
  static const char *const kEnds[] = {"Key", "Button"};
  static const int kMost[] = {8191, 255};
  for (int d = 0; d < kMilDeviceCount; d++) {
    const size_t length = strlen(name), end = strlen(kEnds[d]);
    if (length <= end || strcmp(name + length - end, kEnds[d])) continue;
    const MilAction action = Named(name, length - end);
    if (action == kMilAction_None || !KeptInOurFile(action, (MilDevice)d)) return false;
    s_kept[action][d] = value < 0 || value > kMost[d] ? 0 : value + 1;
    s_read = false;
    return true;
  }
  return false;
}

bool MilControls_Write(FILE *f) {
  bool ok = true;
  for (int a = 0; a < kMilActionCount; a++) {
    if (s_kept[a][0]) ok &= fprintf(f, "%sKey = %d\n", kRows[a].name, s_kept[a][0] - 1) >= 0;
    if (s_kept[a][1]) ok &= fprintf(f, "%sButton = %d\n", kRows[a].name, s_kept[a][1] - 1) >= 0;
  }
  return ok;
}

static void Set(MilAction action, MilDevice device, int value) {
  s_now[action][device] = value;
  if (KeptInOurFile(action, device)) s_kept[action][device] = value == MilControls_First(action, device) ? 0 : value + 1;
  else if (device == kMilDevice_Controller) s_pad_new = true;
  else if (kRows[action].kind == kHost) s_line_new[action] = true;
  else keybinds_set_button(1, kKeybind[action], (SDL_Scancode)value), s_keys_new = true;
}

/* A line of config.ini has one key, or those of ten slots. */
static void WriteLine(MilAction from, MilAction to, const char *name) {
  char line[640] = "", key[64];
  for (int a = from; a <= (int)to; a++) {
    if (!HostName(s_now[a][0], key, sizeof(key))) snprintf(key, sizeof(key), "None");
    snprintf(line + strlen(line), sizeof(line) - strlen(line), "%s%s", a > (int)from ? ", " : "", key);
  }
  launcher_ini_kv_write(snesrecomp_desktop_config_path(), "KeyMap", name, line);
}

static bool WriteLines(void) {
  static const struct { MilAction from, to; const char *name; } kLines[] = {
    {kMilAction_FastForward, kMilAction_FastForward, "Turbo"},
    {kMilAction_SaveStates, kMilAction_SaveStates, "SaveStateMenu"},
    {kMilAction_Rewind, kMilAction_Rewind, "Rewind"},
    {kMilAction_Pause, kMilAction_Pause, "PauseDimmed"},
    {kMilAction_Fullscreen, kMilAction_Fullscreen, "Fullscreen"},
    {kMilAction_VolumeUp, kMilAction_VolumeUp, "VolumeUp"},
    {kMilAction_VolumeDown, kMilAction_VolumeDown, "VolumeDown"},
    {kMilAction_Fps, kMilAction_Fps, "DisplayPerf"},
    {kMilAction_Restart, kMilAction_Restart, "Reset"},
    {kMilAction_Bigger, kMilAction_Bigger, "WindowBigger"},
    {kMilAction_Smaller, kMilAction_Smaller, "WindowSmaller"},
    {kMilAction_Load, kMilAction_LoadLast, "Load"},
    {kMilAction_Save, kMilAction_SaveLast, "Save"},
    {kMilAction_HostScreenshot, kMilAction_HostScreenshot, "Screenshot"},
    {kMilAction_HostPause, kMilAction_HostPause, "Pause"},
    {kMilAction_HostRenderer, kMilAction_HostRenderer, "ToggleRenderer"},
    {kMilAction_HostWide, kMilAction_HostWide, "ToggleWidescreen"}};
  bool any = false;
  for (size_t i = 0; i < sizeof(kLines) / sizeof(*kLines); i++) {
    bool changed = false;
    for (int a = kLines[i].from; a <= (int)kLines[i].to; a++) changed |= s_line_new[a], s_line_new[a] = false;
    if (changed) WriteLine(kLines[i].from, kLines[i].to, kLines[i].name);
    any |= changed;
  }
  return any;
}

static void WritePad(void) {
  enum { kButtons = 12 };
  const char *names[kButtons] = {0};
  char line[160] = "";
  for (int a = 0; kRows[a].kind == kGame; a++) names[kRows[a].command] = MilMenuPad_HostName(s_now[a][1]);
  for (int i = 0; i < kButtons; i++)
    snprintf(line + strlen(line), sizeof(line) - strlen(line), "%s%s", i ? ", " : "", names[i] ? names[i] : "");
  launcher_ini_kv_write(snesrecomp_desktop_config_path(), "GamepadMap", "Controls", line);
}

/* What the host keeps is written and read back at once. Ours is saved with the settings. */
static void Store(void) {
  if (s_keys_new) keybinds_save();
  if (s_pad_new) WritePad(), ConfigReloadGamepadMap(snesrecomp_desktop_config_path());
  if (WriteLines()) ConfigReloadKeyMap(snesrecomp_desktop_config_path());
  s_keys_new = s_pad_new = false;
}

/* ---- In the settings ---- */

static struct { bool asks; MilAction action; MilDevice device; char note[160]; } s_question;

const char *MilControls_Label(MilAction action) { return kRows[action].label; }

const char *MilControls_Help(MilAction action) {
  if (action >= kMilAction_Load && action <= kMilAction_LoadLast) return "Loads the save state in this slot at once.";
  if (action >= kMilAction_Save && action <= kMilAction_SaveLast) return "Saves the game in this slot at once.";
  return kRows[action].help;
}

const char *MilControls_Heading(MilAction action) {
  return action == kMilAction_Load ? "Save states" : kRows[action].heading;
}

bool MilControls_IsChanged(MilAction action, MilDevice device) {
  return MilControls_Get(action, device) != MilControls_First(action, device);
}

int MilControls_Changes(void) {
  int count = 0;
  for (int a = 0; a < kMilAction_Shown; a++)
    for (int d = 0; d < kMilDeviceCount; d++) count += MilControls_IsChanged((MilAction)a, (MilDevice)d);
  return count;
}

void MilControls_Ask(MilAction action, MilDevice device) {
  s_question.asks = true, s_question.note[0] = '\0';
  s_question.action = action, s_question.device = device;
}

void MilControls_StopAsking(void) { s_question.asks = false; }
bool MilControls_Asks(void) { return s_question.asks; }
const char *MilControls_Note(void) { return s_question.note[0] ? s_question.note : NULL; }
void MilControls_ForgetNote(void) { s_question.note[0] = '\0'; }

static bool Refuse(const char *why) {
  snprintf(s_question.note, sizeof(s_question.note), "%s", why);
  return false;
}

/* Why this action cannot have that, or NULL. */
static const char *Obstacle(MilAction action, MilDevice device, int value) {
  char name[64];
  if (device == kMilDevice_Controller)
    return MilControls_IsGame(action) && !MilMenuPad_HostName(value)
        ? "The game itself cannot use this button. Press another one." : NULL;
  if (MilControls_IsGame(action) ? value > kMilKey_Plain : (value & kMilKey_Plain) >= SDL_SCANCODE_COUNT)
    return "This key does not work for this. Press another one.";
  if (value == KEY(ESCAPE) && action != kMilAction_Settings) return "Esc is only for the settings.";
  if (kRows[action].where == kPages && Fixed(value) != kMilAction_None)
    return "Arrow keys, Enter and Space already have a use in menus. Press another key.";
  if (kRows[action].kind == kHost && !HostName(value, name, sizeof(name)))
    return "This key does not work for this. Press another one.";
  return NULL;
}

static bool Take(MilAction action, MilDevice device, int value) {
  const int before = MilControls_Get(action, device);
  const char *what = device == kMilDevice_Controller ? "button" : "key", *obstacle = Obstacle(action, device, value);
  if (obstacle) return Refuse(obstacle); /* and still asks */
  s_question.asks = false, s_question.note[0] = '\0';
  if (value == before) return false;
  Set(action, device, value);
  int left = before;
  for (MilAction other = kMilAction_None;
       (other = Rival(action, device, value, other)) != kMilAction_None;) {
    /* The first one gets what this had, if nobody is in the way there. */
    const bool shown = other < kMilAction_Shown;
    const bool swap = shown && left && !Obstacle(other, device, left) &&
        Rival(other, device, left, kMilAction_None) == kMilAction_None;
    Set(other, device, swap ? left : 0);
    if (swap) left = 0;
    if (other == kMilAction_Settings) {
      KeepSettings();
      Set(other, device, s_now[other][device]);
    }
    if (!shown) continue;
    char taken[64];
    snprintf(taken, sizeof(taken), "%s", MilControls_NameOf(device, value));
    if (s_now[other][device]) snprintf(s_question.note, sizeof(s_question.note), "%s was used for %s, which now has %s.",
                                       taken, kRows[other].label, MilControls_NameOf(device, s_now[other][device]));
    else snprintf(s_question.note, sizeof(s_question.note), "%s was used for %s, which now has no %s.", taken,
                  kRows[other].label, what);
  }
  Store();
  return true;
}

bool MilControls_TakeKey(int key) {
  if (!s_question.asks) return false;
  if (s_question.device != kMilDevice_Keyboard || !key ||
      (key == KEY(ESCAPE) && s_question.action != kMilAction_Settings)) {
    s_question.asks = !key && s_question.device == kMilDevice_Keyboard;
    return false;
  }
  return Take(s_question.action, kMilDevice_Keyboard, MilControls_IsGame(s_question.action)
              ? key & kMilKey_Plain : key);
}

bool MilControls_TakeButton(int button) {
  if (!s_question.asks) return false;
  if (s_question.device != kMilDevice_Controller || (button & ~kMilButton_WithSelect) == BUTTON(GUIDE)) {
    s_question.asks = false;
    return false;
  }
  return Take(s_question.action, kMilDevice_Controller, MilControls_IsGame(s_question.action)
              ? button & ~kMilButton_WithSelect : button);
}

bool MilControls_Remove(MilAction action, MilDevice device) {
  s_question.asks = false, s_question.note[0] = '\0';
  if (action == kMilAction_Settings) return Refuse("The settings always need one. You can choose another.");
  if (!MilControls_Get(action, device)) return false;
  Set(action, device, 0);
  Store();
  return true;
}

void MilControls_Reset(void) {
  s_question.asks = false, s_question.note[0] = '\0';
  g_mil_config.pad_layout = 0;
  for (int a = 0; a < kMilActionCount; a++)
    for (int d = 0; d < kMilDeviceCount; d++) {
      const int first = MilControls_First((MilAction)a, (MilDevice)d);
      if (MilControls_Get((MilAction)a, (MilDevice)d) != first || KeptInOurFile((MilAction)a, (MilDevice)d))
        Set((MilAction)a, (MilDevice)d, first);
    }
  s_pad_new = true; /* the layout may have changed */
  Store();
  MilControls_Read();
}

void MilControls_LayoutChanged(void) {
  if (!s_read) return;
  for (int a = 0; a < kMilActionCount; a++) {
    const int button = s_now[a][1], plain = button & ~kMilButton_WithSelect;
    if (!KeptInOurFile((MilAction)a, kMilDevice_Controller) || (plain != BUTTON(A) && plain != BUTTON(B))) continue;
    Set((MilAction)a, kMilDevice_Controller, (plain == BUTTON(A) ? BUTTON(B) : BUTTON(A)) | (button - plain));
  }
  ReadButtons();
}
