#include "remaster/page.h"

#include <string.h>

#include "common_rtl.h"
#include "gfx/unpack.h"
#include "patches/game_state.h"
#include "patches/messages.h"
#include "snes/ppu.h"
#include "rom/release.h"
#include "ui/box.h"
#include "ui/names.h"

/* Tiles of the game's font and frames, on the third background. */
enum {
  kDigit = 0x01, kCapital = 0x0B, kDots = 0x94, kLine = 0x97, kMacca = 0x9F, kSlash = 0xAE,
  kLeftSide = 0xAF, kRightSide = 0xB0, kFrameCorner = 0xC4, kFrameEnd = 0xC6, kCardCorner = 0xC7, kUp = 0xCF, kDown = 0xD0,
  kFill = 0xBF, kPillar = 0xBB, kLedge = 0xBE, kLedgeStart = 0xC0, kLedgeEnd = 0xC1, kTile = 0x3FF,
  kFirstFigure = 0xED, kLastFigure = 0xFF, /* somebody who is well, hurt, or badly hurt */
};
enum { kWindowRow = 32 /* the window is on the lower half of the map */, kButtonRow = 14, kLedgeRow = 15, kFirstCard = 19, kCardRows = 5,
       kCardColumns = 10, kPaletteChosen = 1, kOrderCorner = 33, kDemonsCorner = 34 /* the first card above */ };

enum { kFont = 0x5000, kMap = 0x4800 }; /* where the third background has its letters and its cells */

static MilPage s_page;
static MilTextLayer s_box, s_text;
static MilNames s_names;

static int Tile(int row, int column) { return MilTextLayer_Cell(&s_text, row, column) & kTile; }
static bool OnScreen(int row) { return MilTextLayer_RowTop(&s_text, row, kMilFieldHeight) >= 0; }

static char Letter(int tile) {
  static const struct { uint8_t tile; char letter; } kSigns[] = {
    {kDots, '.'}, {0x95, ':'}, {0x96, '.'}, {kLine, '_'}, {0x98, '\''}, {0x99, '!'}, {0x9A, '?'}, {0xA0, '&'},
    {0xA3, '#'}, {0xAD, '>'}, {kSlash, '/'}};
  if (tile >= kDigit && tile < kDigit + 10) return (char)('0' + tile - kDigit);
  if (tile >= kCapital && tile < kCapital + 26) return (char)('A' + tile - kCapital);
  for (int i = 0; i < (int)(sizeof(kSigns) / sizeof(*kSigns)); i++)
    if (kSigns[i].tile == tile) return kSigns[i].letter;
  return 0;
}

static bool IsDigit(uint16_t cell) { return cell >= kDigit && cell < kDigit + 10; }

/* The colour of a cell's ink: the last of its palette. */
static uint32_t Ink(int row, int column) {
  const int palette = MilTextLayer_Cell(&s_text, row, column) >> 10 & 7, y = MilTextLayer_RowTop(&s_text, row, kMilFieldHeight);
  const int first = y >= 0 && MilLayers_Scanlines()[y].mode ? 0 : 2 * 32; /* the first mode has colours for each layer */
  const uint16_t c = g_ppu->cgram[(first + palette * 4 + 3) & 255];
  return 0xFF000000u | (uint32_t)(c & 31) * 255 / 31 << 16 | (uint32_t)(c >> 5 & 31) * 255 / 31 << 8 |
         (uint32_t)(c >> 10 & 31) * 255 / 31;
}

static bool IsFaint(uint32_t color) { return (color >> 16 & 255) < 100 && (color >> 8 & 255) < 100 && (color & 255) < 100; }

static bool IsFigure(uint16_t cell) { return IsDigit(cell) || cell == kSlash || cell == kDots; }

/* Figures such as "35/ 35", which have room for more digits before each number. Returns the last column. */
static int LastFigure(const MilTextRow *row, int first, int end) {
  enum { kMostGap = 3 };
  int last = first;
  for (int i = first; i < end && (IsFigure(row->cells[i]) || row->cells[i] == kMilBlank); i++) {
    if (IsFigure(row->cells[i])) last = i;
    else if (row->cells[last] != kSlash || i - last > kMostGap) break;
  }
  return last;
}

/* The run of characters from `first`, which ends at two empty columns, or where figures and letters meet. */
static void MakePiece(const MilTextRow *row, int first, int end, MilWords *p) {
  memset(p, 0, sizeof(*p));
  p->first = p->last = first;
  p->cells = row->cells;
  p->color = Ink(row->map_row, first);
  if (row->cells[first] == kMacca) {
    p->text = "Macca";
    return;
  }
  p->figures = IsFigure(row->cells[first]);
  bool latin = true;
  if (p->figures) p->last = LastFigure(row, first, end);
  for (int i = first; i < end && !p->figures; i++) {
    const uint16_t cell = row->cells[i], next = i + 1 < end ? row->cells[i + 1] : kMilBlank;
    if (cell == kMilBlank) {
      if (next == kMilBlank || IsFigure(next)) break;
      continue;
    }
    if (i > first && cell == kMacca) break;
    /* "H" and "M" stand right before their figures. */
    if (i == first + 1 && IsFigure(cell)) break;
    p->last = i;
    if (!Letter(cell)) latin = false;
  }
  if (!latin) {
    for (int i = first; i <= p->last; i++)
      if (row->cells[i] != kMilBlank && IsFaint(Ink(row->map_row, i))) p->faint |= 1u << i;
    for (int i = first; i <= p->last && IsFaint(p->color); i++)
      if (row->cells[i] != kMilBlank) p->color = Ink(row->map_row, i);
    if (IsFaint(p->color)) p->faint = 0; /* all of it */
    return;
  }
  int length = 0;
  for (int i = first; i <= p->last; i++)
    if (row->cells[i] != kMilBlank) p->latin[length++] = Letter(row->cells[i]);
    else if (!p->figures) p->latin[length++] = ' ';
  p->text = p->latin;
}

/* One line of text between two columns, as pieces: the names found in it, and what is left. */
static void ReadLine(const MilNames *names, const MilTextLayer *from, int index, int left, int right, bool english, MilLine *out) {
  const MilTextRow *row = &names->rows[index];
  memset(out, 0, sizeof(*out));
  out->row = row->map_row;
  out->y = MilTextLayer_RowTop(from, row->map_row, kMilFieldHeight);
  for (int column = left; column <= right && out->count < kMilWordsInLine;) {
    if (row->cells[column] == kMilBlank) {
      column++;
      continue;
    }
    MilWords *p = &out->piece[out->count++];
    int end = right + 1;
    const MilLabel *found = NULL;
    for (int i = 0; i < names->labels; i++) {
      const MilLabel *label = &names->label[i];
      if (label->row != index || label->last < column) continue;
      if (label->first <= column) found = label;
      else if (label->first < end) end = label->first;
    }
    MakePiece(row, column, end, p);
    if (found) {
      p->last = found->last;
      p->text = english ? found->english : NULL, p->brief = english ? found->brief : NULL;
      p->figures = false;
      p->thing = found->thing, p->number = found->number;
    }
    column = p->last + 1;
  }
}

/* A window's sides on a row of the map. */
static bool FindSides(int row, int *left, int *right) {
  int from = 0, to;
  while (from < kMilColumns && Tile(row, from) != kLeftSide) from++;
  for (to = from + 1; to < kMilColumns && Tile(row, to) != kRightSide;) to++;
  *left = from + 1, *right = to - 1;
  return to < kMilColumns;
}

static void ReadWindow(MilPage *page, int first_row, bool english) {
  int left = 0, right = 0;
  for (int row = first_row; row < MilTextLayer_Rows(&s_text) && !page->window; row++)
    if (OnScreen(row) && FindSides(row, &left, &right)) page->window = true;
  if (!page->window) return;
  page->left = left, page->right = right;
  for (int i = 0; i < s_names.count && page->lines < kMilLines; i++) {
    if (s_names.rows[i].map_row < first_row) continue;
    MilLine *line = &page->line[page->lines];
    ReadLine(&s_names, &s_text, i, left, right, english, line);
    if (line->y >= 0 && line->count) page->lines++;
  }
  for (int row = 0; row < MilTextLayer_Rows(&s_text); row++) {
    const int corner = Tile(row, right + 1);
    if ((corner == kUp || corner == kDown) && OnScreen(row)) *(corner == kUp ? &page->more_above : &page->more_below) = true;
  }
}

/* The words on the buttons are pictures. The game has five sets of them in one packed sheet. */
static void ReadButtons(MilPage *page) {
  enum { kSheet = 0x0DB750, kSets = 5, kSetTiles = 32, kFirstTile = 32, kTileSize = 16, kLabelTiles = 4, kLabel = 0x15C,
         kLabelStep = 5, kColumn = 4, kCompared = 2 * kLabelTiles * kTileSize };
  static const char *const kWords[kSets][kMilButtons] = {
    {"COMP", "MAGIC", "ITEM", "STATUS", "CHANGE"}, {"FIGHT", "TALK", "ESCAPE", "AUTO", NULL},
    {"SWORD", "GUN", "COMP", "ITEM", "DEFEND"}, {"SWORD", "GUN", "MAGIC", "ITEM", "DEFEND"},
    {"ATTACK", "EXTRA", "MAGIC", "RETURN", "DEFEND"}};
  static uint8_t sheet[0x1000];
  static bool unpacked;
  page->chosen = -1;
  if (Tile(kButtonRow, kColumn) != kLabel || !OnScreen(kButtonRow)) return;
  if (!unpacked) MilUnpack(MilRelease_At(kSheet), sheet, sizeof(sheet)), unpacked = true;
  const uint16_t *vram = MilLayers_Vram();
  for (int set = 0; set < kSets; set++) {
    const uint8_t *from = sheet + (kFirstTile + set * kSetTiles) * kTileSize;
    bool same = true;
    /* The first words of two sets are the same, so all of them count. */
    for (int i = 0; i < kMilButtons * kLabelTiles * kTileSize / 2 && same; i++)
      same = vram[(s_text.tiles + kLabel * 8 + (uint32_t)i) & 0x7FFF] == (from[2 * i] | from[2 * i + 1] << 8);
    if (!same) continue;
    for (int i = 0; i < kMilButtons && kWords[set][i]; i++) {
      page->button[page->buttons++] = kWords[set][i];
      if ((MilTextLayer_Cell(&s_text, kButtonRow, kColumn + i * kLabelStep) >> 10 & 7) == kPaletteChosen) page->chosen = i;
    }
    return;
  }
}

static int Number(int row, int first, int last) {
  int value = -1;
  for (int i = first; i <= last; i++)
    if (IsDigit((uint16_t)Tile(row, i))) value = (value < 0 ? 0 : value) * 10 + Tile(row, i) - kDigit;
  return value;
}

/* Six cards in two rows: a name, a sign for how one is, and what is left of HP and MP. */
static void ReadParty(MilPage *page, bool english) {
  enum { kLetterH = 0x12, kSign = 4, kFirstDigit = 5 };
  page->party = Tile(kFirstCard - 1, 1) == kCardCorner && OnScreen(kFirstCard + kCardRows);
  for (int i = 0; i < kMilMembers && page->party; i++) {
    MilMember *m = &page->member[i];
    const int row = kFirstCard + i / 3 * kCardRows, column = 2 + i % 3 * kCardColumns;
    /* Beside a little figure, or both in one row over a word: the game has a setting for that. */
    const bool words = Tile(row + 1, column) == kLetterH;
    m->shown = words || Tile(row + 1, column + kSign - 1) == kLetterH;
    if (!m->shown) continue;
    if (words) {
      m->hp = Number(row + 1, column + 1, column + 3);
      m->mp = Number(row + 1, column + 5, column + 7);
    } else {
      m->hp = Number(row + 1, column + kFirstDigit - 1, column + kFirstDigit + 2);
      m->mp = Number(row + 2, column + kFirstDigit - 1, column + kFirstDigit + 2);
    }
    for (int k = 0; k < s_names.count; k++) {
      MilLine line;
      if (s_names.rows[k].map_row != row) continue;
      ReadLine(&s_names, &s_text, k, column, column + kCardColumns - 3, english, &line);
      if (line.count) m->name = line.piece[0];
      if (!m->name.thing) m->name.text = NULL;
    }
  }
}

/* The computer's demons to summon or dismiss, or the places of a new order. The first three cards are always in sight. */
static void ReadUppers(MilPage *page) {
  enum { kRecords = 0x1000, kRecordSize = 0x60,
         kRecordsEnd = 0x540, kFirstDemon = 2, kNewOrder = 0x040C, kUsed = 0x80, kAcross = 3 };
  page->next = kMilNobody;
  if (!s_text.shown || s_text.tiles != kFont || s_text.map != kMap || MilTextLayer_Rows(&s_text) <= kWindowRow) return;
  const int corner = Tile(kOrderCorner, 1) == kCardCorner ? kOrderCorner : kDemonsCorner;
  const int top = MilTextLayer_RowTop(&s_text, corner, kMilFieldHeight);
  if (Tile(corner, 1) != kCardCorner || top < 0 || top >= kMilFieldHeight / 2) return;
  page->ordering = corner == kOrderCorner;
  for (int i = 0; i < (page->ordering ? kMilMembers : kMilUppers); i++) {
    const int row = corner + i / kAcross * kCardRows, column = 2 + i % kAcross * kCardColumns;
    MilUpper *u = &page->upper[i];
    if (Tile(row, 1) != kCardCorner) break;
    page->uppers++;
    u->record = page->ordering ? g_ram[kNewOrder + 2 * i] | g_ram[kNewOrder + 2 * i + 1] << 8 : (kFirstDemon + i) * kRecordSize;
    if (u->record % kRecordSize || u->record >= kRecordsEnd || !(g_ram[kRecords + u->record + 1] & kUsed))
      u->record = kMilNobody;
    for (int x = column; !page->ordering && x < column + kCardColumns - 2; x++)
      if (Tile(row + 3, x) == kMacca) u->cost = Number(row + 3, x + 1, column + kCardColumns - 3);
  }
}

/* The words YES and NO have a little window of their own beside the box. */
static void ReadAnswer(MilPage *page) {
  enum { kY = 0x23, kE = 0x0F, kS = 0x1D };
  page->asks = false;
  for (int row = 0; row < MilTextLayer_Rows(&s_box); row++)
    for (int x = 1; x + 3 < kMilColumns; x++) {
      if ((MilTextLayer_Cell(&s_box, row, x) & kTile) != kY || (MilTextLayer_Cell(&s_box, row, x + 1) & kTile) != kE ||
          (MilTextLayer_Cell(&s_box, row, x + 2) & kTile) != kS) continue;
      if ((MilTextLayer_Cell(&s_box, row, x - 1) & kTile) != kLeftSide) continue;
      if (MilTextLayer_RowTop(&s_box, row, kMilFieldHeight) < 0) continue;
      page->asks = true;
      page->answer = (MilTextLayer_Cell(&s_box, row, x) >> 10 & 7) != kPaletteChosen;
      return;
    }
}

/* Whether the box is empty as the game draws it, or is about to be. */
static bool IsEmpty(const MilPage *page, int right) {
  enum { kPaper = 1 }; /* the letters have the colours above it */
  const MilSaying *saying;
  int gone;
  if (!MilMessages_Emptied()) return false;
  if (MilMessages_Leaving(&saying, &gone)) return true;
  for (int y = page->box_top; y < page->box_bottom; y++)
    for (int x = page->box_left; x < right; x++)
      if (MilTextLayer_Pixel(&s_box, x, y) > kPaper) return false;
  return true;
}

static void ReadBox(MilPage *page, bool english) {
  int right;
  page->box = s_box.tiles == kFont &&
              MilBox_Find(&s_box, kMilFieldHeight, &page->box_left, &page->box_top, &right, &page->box_bottom);
  if (!page->box) return;
  page->known = (english ? MilBox_Text : MilBox_Original)(page->message, sizeof(page->message), &page->shown);
  if (!page->known) *page->message = 0, page->shown = 0, page->known = IsEmpty(page, right);
  /* A question is answered when all of it has been read. */
  const bool more = english && page->known && MilBox_HasMore();
  page->waiting = more || MilGameState_Wait() == kMilWait_Message;
  if (!more) ReadAnswer(page);
}

static void PlaceCursor(MilPage *page, const MilLayers *layers) {
  enum { kTall = 24, kCardLeft = 10, kCardWidth = 80, kSecondRow = 180, kPartyTop = 130 };
  const int *c = layers->cursor, middle = (c[1] + c[3]) / 2;
  page->cursor_line = page->cursor_member = page->cursor_upper = -1;
  if (c[2] <= c[0]) return;
  if (c[3] - c[1] > kTall) {
    int col = (c[0] - kCardLeft + kCardWidth / 2) / kCardWidth;
    if (col < 0) col = 0;
    if (col > 2) col = 2;
    for (int i = 0; i < page->uppers; i += 3) {
      const int y = MilTextLayer_RowTop(&s_text, (page->ordering ? kOrderCorner : kDemonsCorner) + i / 3 * kCardRows, kMilFieldHeight);
      if (y >= 0 && middle >= y && middle < y + kCardRows * 8) {
        page->cursor_upper = i + col < page->uppers ? i + col : -1;
        return;
      }
    }
    if (page->party && middle > kPartyTop)
      page->cursor_member = col + (middle >= kSecondRow ? 3 : 0);
    return;
  }
  page->cursor_first = (c[0] + 4) / 8, page->cursor_last = (c[2] - 1) / 8;
  for (int i = 0; i < page->lines; i++)
    if (middle >= page->line[i].y - 4 && middle < page->line[i].y + 12) page->cursor_line = i;
}

static void ReadFoes(MilPage *page) {
  enum { kRow = 1 };
  page->foes_left = kMilColumns, page->foes_right = 0;
  for (int x = 0; x < kMilColumns; x++) {
    if (Tile(kRow, x) < kFirstFigure || Tile(kRow, x) > kLastFigure) continue;
    if (x < page->foes_left) page->foes_left = x;
    page->foes_right = x + 1;
  }
}

/* Over a door the game hangs a small panel with one word. */
static void ReadSign(MilPage *page) {
  enum { kRow = 3, kLeft = 12, kRight = 19, kPanelLeft = 0xBC };
  if (Tile(kRow, kLeft - 1) != kPanelLeft || Tile(kRow, kRight + 1) != kPillar || !OnScreen(kRow)) return;
  int length = 0;
  for (int x = kLeft; x <= kRight; x++) {
    const char letter = Letter(Tile(kRow, x));
    if (letter || length) page->sign[length++] = letter ? letter : ' ';
  }
  while (length && page->sign[length - 1] == ' ') length--;
  page->sign[length] = 0;
}

int MilPage_FontLine(int tile, int line) {
  const uint32_t tiles = s_text.shown && s_text.tiles ? s_text.tiles : kFont;
  const uint16_t word = MilLayers_Vram()[(tiles + (uint32_t)tile * 8 + (uint32_t)line) & 0x7FFF];
  return word & word >> 8 & 0xFF;
}

static bool IsBlack(int row, int column) {
  const int palette = MilTextLayer_Cell(&s_text, row, column) >> 10 & 7;
  for (int i = 1; i < 4; i++)
    if (g_ppu->cgram[2 * 32 + palette * 4 + i]) return false;
  return true;
}

/* In the ending the game makes the party's cards and their frame black. The scene above can be in another mode. */
static bool IsBare(void) {
  return !MilLayers_Scanlines()[kMilFieldHeight * 3 / 4].mode && IsBlack(kLedgeRow, 1) && IsBlack(kFirstCard - 1, 1);
}

static MilScreen WhichScreen(const MilLayers *l) {
  enum { kListRow = 6, kFootRow = 26, kFootLeft = 0xC3, kFootRight = 0xC2 };
  if (!l->valid) return kMilScreen_None;
  if (!s_text.shown || s_text.tiles != kFont || s_text.map != kMap ||
      (MilLayers_Scanlines()[kMilFieldHeight / 4].mode > 1 && !IsBare())) return kMilScreen_Other;
  if (Tile(kListRow - 1, 0) == kFrameCorner && Tile(kListRow - 1, kMilColumns - 1) == kFrameEnd && OnScreen(kListRow))
    return kMilScreen_List;
  for (int row = 0; row < MilTextLayer_Rows(&s_text); row++) { /* the party's new order, on cards above */
    const int y = Tile(row, 1) == kCardCorner ? MilTextLayer_RowTop(&s_text, row, kMilFieldHeight) : -1;
    if (y >= 0 && y < kMilFieldHeight / 2) return kMilScreen_Other;
  }
  if (Tile(kFootRow, 1) == kFootLeft && Tile(kFootRow, kMilColumns - 2) == kFootRight && OnScreen(kFootRow))
    return kMilScreen_World;
  if (Tile(kLedgeRow, 0) == kLedgeEnd && Tile(kLedgeRow, 1) == kLedgeStart && Tile(kLedgeRow, 2) == kLedge &&
      OnScreen(kLedgeRow)) return kMilScreen_View;
  return kMilScreen_Other;
}

bool MilPage_DangerBar(const MilLayers *layers, bool outdoors, MilArea *bar) {
  static const MilArea kLedge = {40, 116, 216, 138}, kFootOfMap = {16, 190, 240, 215};
  enum { kWidth = 148, kWidthOutdoors = 76, kHeight = 6 };
  return MilLayers_Inside(layers, kMilInterface, outdoors ? &kFootOfMap : &kLedge, bar) &&
         bar->right - bar->left == (outdoors ? kWidthOutdoors : kWidth) && bar->bottom - bar->top == kHeight;
}

bool MilPage_IsBare(void) {
  MilTextLayer_Read(&s_text, 2, kMilFieldHeight);
  if (MilLayers_Scanlines()[kMilFieldHeight * 3 / 4].mode > 1) return true; /* the names of who made it, over a turning picture */
  return s_text.shown && s_text.tiles == kFont && s_text.map == kMap && Tile(kLedgeRow, 1) == kLedgeStart && IsBare();
}

int MilPage_Lines(int layer, bool english, const MilLine **lines) {
  enum { kFontTiles = 0x5000 };
  static MilTextLayer text;
  static MilNames names;
  static MilLine line[kMilLines];
  int count = 0;
  *lines = line;
  if (!MilScript_Load()) return 0;
  MilTextLayer_Read(&text, layer, kMilFieldHeight);
  if (!text.shown || text.tiles != kFontTiles) return 0;
  MilNames_Read(&names, &text, kMilFieldHeight);
  for (int i = 0; i < names.count && count < kMilLines; i++) {
    ReadLine(&names, &text, i, 0, kMilColumns - 1, english, &line[count]);
    if (line[count].y >= 0 && line[count].count) count++;
  }
  return count;
}

/* What points into the page itself, or into the rows read for it, points into the copies. */
static const void *Moved(const void *at, const MilNames *names) {
  const uintptr_t from = (uintptr_t)&s_names, place = (uintptr_t)at;
  return place >= from && place < from + sizeof(s_names) ? (const char *)names + (place - from) : at;
}

static void CopyWords(MilWords *to, const MilWords *from, const MilNames *names) {
  *to = *from;
  to->cells = Moved(from->cells, names), to->brief = Moved(from->brief, names);
  to->text = from->text == from->latin ? to->latin : Moved(from->text, names);
}

void MilPage_Copy(MilPage *to, MilNames *names, const MilPage *page) {
  *names = s_names;
  *to = *page;
  for (int i = 0; i < page->lines; i++)
    for (int k = 0; k < page->line[i].count; k++) CopyWords(&to->line[i].piece[k], &page->line[i].piece[k], names);
  for (int i = 0; i < kMilMembers; i++) CopyWords(&to->member[i].name, &page->member[i].name, names);
}

const MilPage *MilPage_Read(const MilLayers *layers, bool english) {
  MilPage *page = &s_page;
  memset(page, 0, sizeof(*page));
  page->cursor_line = page->cursor_member = page->cursor_upper = page->chosen = page->next = -1;
  english = english && MilScript_Load();
  MilTextLayer_Read(&s_text, 2, kMilFieldHeight);
  MilTextLayer_Read(&s_box, 0, kMilFieldHeight);
  page->screen = WhichScreen(layers);
  if (page->screen == kMilScreen_Other) {
    ReadBox(page, english);
    ReadUppers(page);
    if (!page->uppers) return page;
    MilNames_Read(&s_names, &s_text, kMilFieldHeight);
    ReadParty(page, english);
    for (int i = kMilMembers - 1; i >= 0 && page->ordering; i--)
      if (page->member[i].shown) page->next = i;
    PlaceCursor(page, layers);
    return page;
  }
  if (page->screen == kMilScreen_None || page->screen == kMilScreen_World) return page;
  page->bare = page->screen == kMilScreen_View && IsBare();
  if (page->bare) {
    ReadBox(page, english);
    return page;
  }
  MilNames_Read(&s_names, &s_text, kMilFieldHeight);
  ReadBox(page, english);
  if (page->screen == kMilScreen_List) {
    ReadWindow(page, 0, english);
  } else {
    ReadWindow(page, kWindowRow, english);
    ReadButtons(page);
    if (!page->window) ReadParty(page, english);
    ReadFoes(page);
    ReadSign(page);
  }
  PlaceCursor(page, layers);
  return page;
}
