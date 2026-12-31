#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "config/runtime_config.h"
#include "game/battle.h"
#include "game/demons.h"
#include "game/describe.h"
#include "game/foresight.h"
#include "patches/messages.h"
#include "remaster/lower.h"
#include "remaster/ui.h"
#include "ui/box.h"
#include "ui/cells.h"
#include "ui/script.h"

/* The game's windows: what somebody says, and lists to choose from. */

enum { kPad = 28, kTextSize = 36, kRowSize = 32, kRowHeight = 46, kColumnWidth = 28, kHeadingSize = 28 };

static void DrawArrow(MilPaint *p, float x, float y, MilIcon icon) {
  const float dip = 3 * sinf((float)(snes_frame_counter % 60) * 0.10472f);
  MilIcon_Draw(p, icon, x, y + 6 + dip, 24, MilTheme_Gold());
}

/* The game's own characters are taller than ours: with this size a pixel of theirs is as large as one of the letters'. */
static float SizeFor(const char *text, float size) { return MilCell_In(text) ? size * 4 / 3 : size; }

static float MessageWidth(const MilFrame *f) { return fminf(1180, f->paint.width - 2 * f->margin); }

/* The box as the game draws it, for writing that there is no English for. Returns its height. */
static float DrawBoxPicture(MilFrame *f, float x, float y, float w, bool paint) {
  static uint32_t part[kBoxRows * 8 * kBoxWidth];
  const MilPage *page = f->page;
  const int height = page->box_bottom - page->box_top;
  if (height <= 0 || height > kBoxRows * 8) return 0;
  /* In whole pixels, as large as fits. */
  float dot = floorf(w / (kBoxWidth * f->pixel_aspect) * f->paint.scale) / f->paint.scale;
  dot = fminf(dot, floorf(5 * f->paint.scale) / f->paint.scale);
  if (paint) {
    for (int row = 0; row < height; row++)
      memcpy(&part[row * kBoxWidth], &f->layers->pixels[kMilFigures][page->box_top + row][page->box_left],
             sizeof(uint32_t) * kBoxWidth);
    MilPaint_Sprite(&f->paint, part, kBoxWidth, kBoxWidth, height, x, y, kBoxWidth * dot * f->pixel_aspect,
                    (float)height * dot, 1);
  }
  return (float)height * dot;
}

/* "Okamoto: What?" has somebody's name in front. Returns the length of that name, or 0. `colon` gets that of the colon. */
static int SpeakerLength(const char *text, int *colon) {
  enum { kLongest = 24, kColon = 0x96, kLongestOriginal = 12 };
  *colon = 1;
  if (MilCell_In(text)) {
    int at = 0;
    while (at < kLongestOriginal * kMilCell_Bytes && MilCell_At(text + at) && MilCell_At(text + at) != (kMilLetters | kColon))
      at += kMilCell_Bytes;
    *colon = kMilCell_Bytes;
    return MilCell_At(text + at) == (kMilLetters | kColon) ? at : 0;
  }
  const int length = (int)strcspn(text, ":.!?\n\"");
  return length && length <= kLongest && text[length] == ':' && (text[length + 1] == ' ' || text[length + 1] == '\n')
      ? length : 0;
}

/* YES and NO, above the right end of the message. */
static void DrawAnswers(MilFrame *f, float bottom) {
  enum { kEdge = 14, kGap = 8, kWidth = 190, kAnswers = 2, kIndent = 24 };
  static const char *const kWords[kAnswers] = {"Yes", "No"};
  MilPaint *p = &f->paint;
  const float h = kAnswers * kRowHeight + 2 * kEdge - 4, y = fmaxf(bottom - kGap - h, 12);
  const float right = fminf((p->width + MessageWidth(f)) / 2, MilUi_ButtonsLeft(f, y) - 24), x = right - kWidth;
  MilUi_Box(p, kMilBox_List, x, y, kWidth, h, MilTheme_Edge());
  for (int i = 0; i < kAnswers; i++) {
    const float at = y + kEdge + (float)i * kRowHeight;
    if (i == f->page->answer) MilUi_Cursor(p, x + kEdge, at, kWidth - 2 * kEdge, kRowHeight - 4);
    MilPaint_Text(p, kMilFace_Text, kTextSize, x + kEdge + kIndent, at, kMilAlign_Left, MilTheme_Text(), kWords[i]);
    MilUi_AnswerChip(p, i, x - 10, at + 2);
  }
}

/* ---- What a fight reports ---- */

static bool IsLetter(char c) { return (c & 0x80) || (c >= '0' && c <= '9') || ((c | 32) >= 'a' && (c | 32) <= 'z'); }

/* Whether a name stands by itself. What follows it in Japanese is written close to it, but mostly in the other kana. */
static bool StandsAlone(const char *text, const char *at, const char *end) {
  enum { kKana = 0x25, kKatakana = 0x5C, kKanaEnd = 0x94 };
  if (!MilCell_At(at)) return !(at > text && IsLetter(at[-1])) && !IsLetter(*end);
  const int before = at >= text + kMilCell_Bytes ? MilCell_At(at - kMilCell_Bytes) & 0x3FF : 0;
  const int last = MilCell_At(end - kMilCell_Bytes) & 0x3FF, next = MilCell_At(end) & 0x3FF;
  if (before >= kKana && before < kKanaEnd) return false;
  return !(last >= kKatakana && last < kKanaEnd && next >= kKatakana && next < kKanaEnd);
}

/* Whom the message names, in blue if they are with the party and in red if not. */
static bool TintName(const MilSaying *s, const char *text, MilTint *tint) {
  static const uint32_t kAlly = 0xFF7CC4FF, kFoe = 0xFFFF8A7A;
  char name[64];
  (MilCell_In(text) ? MilScript_WhoOriginal : MilScript_Who)(s->value[kMilInsert_Who], name, sizeof(name));
  const size_t length = strlen(name);
  const char *at = length ? strstr(text, name) : NULL;
  while (at && !StandsAlone(text, at, at + length)) at = strstr(at + 1, name);
  if (at) *tint = (MilTint){at, at + length, s->value[kMilInsert_Who] & kMilFoe ? kFoe : kAlly};
  return at != NULL;
}

/* Somebody does something. */
static bool IsDeed(int number) {
  return (number >= 0x6010 && number <= 0x6012) || number == 0x6019 || number == 0x6033 || number == 0x6034 ||
      number == 0x603A || number == 0x603B || (number >= 0x603E && number <= 0x603F) || number == 0x6042 ||
      number == 0x6043 || (number >= 0x60AF && number <= 0x60F2);
}

/* What came of it. */
static bool IsOutcome(int number) {
  return (number >= 0x6013 && number <= 0x6020 && number != 0x6019) || (number >= 0x6035 && number <= 0x6039) ||
      number == 0x6040 || (number >= 0x6044 && number <= 0x604B && number != 0x6048 && number != 0x604A) ||
      (number >= 0x604E && number <= 0x606E) || (number >= 0x6079 && number <= 0x60AE) ||
      (number >= 0x60F3 && number <= 0x6104);
}

enum { kReport = 3 * kMilMaxEnglish };
static char s_deed[kReport];
static MilSaying s_by;

void MilUi_ForgetMessages(void) { *s_deed = 0, s_by.number = 0; }

static bool IsFight(void) {
  enum { kState = 0x07A5, kFighting = 1 };
  return g_ram[kState] & kFighting;
}

/* In a fight the deed stays above what comes of it. Fills in both, and the names' colours. False if it is no report. */
static bool Report(const MilPage *page, char *text, int *shown, MilTint *tints, int *tint_count) {
  const MilSaying *said;
  const int count = MilMessages_Now(&said), number = count ? said[count - 1].number : 0;
  const bool outcome = IsOutcome(number) && (number != 0x6035 || s_by.number == 0x6034);
  *tint_count = 0;
  if (!IsFight() || MilBattle_Commanded() >= 0 || !page->known || page->asks ||
      (!outcome && !IsDeed(number) && number != 0x6035)) {
    MilUi_ForgetMessages();
    return false;
  }
  if (!outcome) {
    if (IsDeed(number)) snprintf(s_deed, sizeof(s_deed), "%s", page->message), s_by = said[count - 1];
    else MilUi_ForgetMessages();
  }
  size_t above = 0;
  if (outcome && *s_deed) above = (size_t)snprintf(text, kReport, "%s\n", s_deed);
  if (above >= kReport) above = 0;
  if (above && TintName(&s_by, text, &tints[*tint_count])) ++*tint_count;
  snprintf(text + above, kReport - above, "%s", page->message);
  if (TintName(&said[count - 1], text + above, &tints[*tint_count])) ++*tint_count;
  *shown = (int)above + page->shown;
  return true;
}

void MilUi_Message(MilFrame *f, float bottom) {
  MilPaint *p = &f->paint;
  const MilPage *page = f->page;
  const float w = MessageWidth(f), inner = w - 2 * kPad - 30, two = 2 * kTextSize * 1.22f;
  static char report[kReport];
  MilTint tints[2];
  int shown = page->shown, tint_count;
  const bool fight = Report(page, report, &shown, tints, &tint_count);
  const char *text = fight ? report : page->message;
  char speaker[48] = "";
  int colon;
  const int name = page->known && !fight ? SpeakerLength(text, &colon) : 0;
  if (name) {
    snprintf(speaker, sizeof(speaker), "%.*s", name, text);
    const int skip = name + colon + (int)strspn(text + name + colon, " \n");
    text += skip, shown = shown > skip ? shown - skip : 0;
  }
  const float size = SizeFor(text, kTextSize), words = page->known
      ? MilPaint_Paragraph(p, kMilFace_Text, size, 0, 0, inner, 0, text, -1, false)
      : DrawBoxPicture(f, 0, 0, inner, false);
  const float h = fmaxf(words, two) + 2 * kPad - 14;
  const float x = (p->width - w) / 2, y = bottom - h;
  MilUi_Box(p, kMilBox_Window, x, y, w, h, MilTheme_Edge());
  if (*speaker) {
    const float tag = MilPaint_TextWidth(p, kMilFace_Strong, 28, speaker) + 44;
    MilUi_Box(p, kMilBox_Tag, x + 22, y - 32, tag, 42, MilTheme_Gold());
    MilPaint_Text(p, kMilFace_Strong, 28, x + 44, y - 28, kMilAlign_Left, MilTheme_Gold(), speaker);
  }
  MilPaint_Tint(tints, tint_count);
  if (page->known) MilPaint_Paragraph(p, kMilFace_Text, size, x + kPad, y + kPad - 8, inner, MilTheme_Text(),
                                        text, shown, true);
  else DrawBoxPicture(f, x + kPad, y + kPad - 6, inner, true);
  MilPaint_Tint(NULL, 0);
  if (page->asks && !MilLower_IsOn()) DrawAnswers(f, y);
  if (page->waiting) DrawArrow(p, x + w - 34, y + h - 32, kMilIcon_Down);
}

/* The row keeps the columns of the game's line, stretched to the width of the window. */
static void DrawRow(MilFrame *f, int index, float x, float y, float w) {
  MilPaint *p = &f->paint;
  const MilPage *page = f->page;
  const MilLine *line = &page->line[index];
  const float column = w / (float)(page->right - page->left + 1);
  const bool chosen = index == page->cursor_line;
  if (chosen) {
    const int first = page->cursor_first > page->left ? page->cursor_first : page->left;
    const int last = page->cursor_last < page->right ? page->cursor_last : page->right;
    float after = 12;
    for (int i = 0; i < line->count; i++)
      if (line->piece[i].first == last || line->piece[i].first == last + 1) after = -8; /* another column begins here */
    MilUi_Cursor(p, x + (float)(first - page->left) * column - 12, y, (float)(last - first + 1) * column + 12 + after,
                 kRowHeight - 4);
  }
  for (int i = 0; i < line->count; i++) {
    const MilWords *piece = &line->piece[i];
    const float start = x + (float)(piece->first - page->left) * column,
        end = x + (float)(piece->last + 1 - page->left) * column;
    const float next = i + 1 < line->count ? x + (float)(piece[1].first - page->left) * column : x + w;
    const bool plain = (piece->color >> 16 & 255) > 200 && (piece->color >> 8 & 255) > 200;
    const uint32_t ink = plain ? MilTheme_Text() : piece->color;
    if (piece->figures) MilUi_Piece(p, piece, kMilFace_Strong, kRowSize, end, y + 3, end - start + column,
                                    kMilAlign_Right, ink);
    else MilUi_Piece(p, piece, kMilFace_Text, kRowSize, start + 10, y + 3, fmaxf(next - start - 20, 30),
                     kMilAlign_Left, ink);
  }
}

const MilWords *MilUi_Chosen(const MilPage *page) {
  if (page->cursor_line < 0) return NULL;
  const MilLine *line = &page->line[page->cursor_line];
  for (int i = 0; i < line->count; i++)
    if ((line->piece[i].thing == kMilThing_Item || line->piece[i].thing == kMilThing_Skill ||
         line->piece[i].thing == kMilThing_Demon) &&
        line->piece[i].last >= page->cursor_first && line->piece[i].first <= page->cursor_last)
      return &line->piece[i];
  return NULL;
}

float MilUi_Details(MilPaint *p, MilThing thing, int number, float x, float y, float w, bool paint) {
  char facts[256] = "", words[kMilMaxEnglish] = "";
  if (thing == kMilThing_Item) MilDescribe_Item(number, words, sizeof(words)), MilDescribe_ItemFacts(number, facts, sizeof(facts));
  if (thing == kMilThing_Skill) MilDescribe_Skill(number, words, sizeof(words)), MilDescribe_SkillFacts(number, facts, sizeof(facts));
  if (!*words && !*facts) return 0;
  const char *name = MilScript_Shown(thing, number);
  const float top = y;
  const uint32_t ink = thing == kMilThing_Skill ? MilUi_SkillInk(number) : MilTheme_Gold();
  if (paint) MilPaint_TextFit(p, kMilFace_Strong, 32, x, y, w, kMilAlign_Left, ink, name ? name : "");
  y += 44;
  if (*words) y += MilPaint_Paragraph(p, kMilFace_Text, 28, x, y, w, MilTheme_Text(), MilUi_WithSides(words), -1, paint) + 8;
  if (*facts) y += MilPaint_Paragraph(p, kMilFace_Text, 24, x, y, w, MilTheme_Dim(), MilUi_WithSides(facts), -1, paint);
  if (thing == kMilThing_Item) y += MilUi_Wear(p, number, x, y, w, paint);
  return y - top;
}

/* One of the party's demons, beside a list of them. */
static void DrawDemon(MilFrame *f, int demon, float x, float bottom, float w) {
  MilPaint *p = &f->paint;
  const float fade = p->fade, inner = w - 2 * kPad;
  p->fade = 0; /* to measure it */
  const float h = MilUi_DemonPage(p, demon, NULL, true, 0, 0, inner) + 2 * kPad - 6;
  p->fade = fade;
  const float y = fmaxf(bottom - h, 12);
  MilUi_Box(p, kMilBox_Window, x, y, w, h, MilTheme_Edge());
  MilUi_DemonPage(p, demon, NULL, true, x + kPad, y + kPad - 4, inner);
}

/* About an item or a skill, with what the attack would do. Returns the height, 0 for nothing. */
static float Told(MilFrame *f, const MilWords *words, float x, float y, float w, bool paint) {
  const float inner = w - 2 * kPad;
  const float told = MilUi_Details(&f->paint, words->thing, words->number, 0, 0, inner, false);
  const float odds = MilUi_Forecast(&f->paint, 0, 0, inner, false);
  const float h = told + odds + (odds > 0 ? 14 : 0) + 2 * kPad - 10;
  if (h < 2 * kPad) return 0;
  if (!paint) return h;
  MilUi_Box(&f->paint, kMilBox_List, x, y, w, h, MilTheme_Edge());
  MilUi_Details(&f->paint, words->thing, words->number, x + kPad, y + kPad - 8, inner, true);
  if (odds <= 0) return h;
  MilPaint_Fill(&f->paint, x + kPad, y + kPad + told - 2, inner, 1.5f, MilTheme_Edge());
  MilUi_Forecast(&f->paint, x + kPad, y + kPad + told + 6, inner, true);
  return h;
}

/* Beside the list, on the floor it stands on. */
static void DrawDetails(MilFrame *f, float x, float bottom) {
  enum { kLeast = 380, kMost = 640, kMostDemon = 860 };
  const MilWords *words = MilUi_Chosen(f->page);
  const float room = f->view_x + f->view_w - f->margin * 1.5f - x, w = fminf(room, kMost);
  if (!g_mil_config.descriptions || !words || w < kLeast) return;
  if (words->thing != kMilThing_Demon) Told(f, words, x, bottom - Told(f, words, 0, 0, w, false), w, true);
  else if (MilDemon_Owned(words->number)) DrawDemon(f, words->number, x, bottom, fminf(room, kMostDemon));
}

/* A list to answer a demon from, two words to a row: what each would lead to. */
static float Replies(MilFrame *f, float x, float y, float w, bool paint) {
  enum { kOffPicture = -1000 };
  const MilPage *page = f->page;
  const MilWords *reply[kMilMostAnswers];
  int count = 0;
  bool any = false;
  for (int i = 0; i < page->lines; i++)
    for (int k = 0; k < page->line[i].count; k++) {
      if (count == kMilMostAnswers || !page->line[i].piece[k].text) return 0;
      reply[count++] = &page->line[i].piece[k];
    }
  for (int i = 0; i < count; i++) any |= MilUi_AnswerChip(&f->paint, i, kOffPicture, kOffPicture) > 0;
  const float h = (float)count * kRowHeight + 16;
  if (!any) return 0;
  if (!paint) return h;
  MilUi_Box(&f->paint, kMilBox_Plate, x, y, w, h, MilTheme_Edge());
  for (int i = 0; i < count; i++) {
    const float at = y + 8 + (float)i * kRowHeight, chip = MilUi_AnswerChip(&f->paint, i, x + w - 12, at + 4);
    MilPaint_TextFit(&f->paint, kMilFace_Text, kRowSize, x + 20, at + 3, w - 44 - chip, kMilAlign_Left, MilTheme_Text(),
                     reply[i]->text);
  }
  return h;
}

typedef struct ListSize { float w, h, inner, heading; } ListSize;

/* `heading`: with the message above it. */
static ListSize Measure(MilFrame *f, bool heading) {
  const MilPage *page = f->page;
  ListSize s = {.inner = (float)(page->right - page->left + 1) * kColumnWidth};
  s.w = s.inner + 2 * kPad;
  if (heading && page->box) s.heading = 10 + (page->known
        ? MilPaint_Paragraph(&f->paint, kMilFace_Text, SizeFor(page->message, kHeadingSize), 0, 0, s.inner, 0, page->message, -1, false)
        : DrawBoxPicture(f, 0, 0, s.inner, false));
  s.h = s.heading + (float)page->lines * kRowHeight + 2 * kPad - 16;
  return s;
}

static void DrawRows(MilFrame *f, const ListSize *s, float x, float y) {
  MilPaint *p = &f->paint;
  const MilPage *page = f->page;
  MilUi_Box(p, kMilBox_List, x, y, s->w, s->h, MilTheme_Edge());
  float at = y + kPad - 10;
  if (s->heading > 0) {
    if (page->known) MilPaint_Paragraph(p, kMilFace_Text, SizeFor(page->message, kHeadingSize), x + kPad, at, s->inner, MilTheme_Text(),
                                          page->message, page->shown, true);
    else DrawBoxPicture(f, x + kPad, at, s->inner, true);
    at += s->heading;
    MilPaint_Fill(p, x + kPad, at - 7, s->inner, 1.5f, MilTheme_Edge());
  }
  if (page->more_above) MilIcon_Draw(p, kMilIcon_Up, x + s->w - 16, at + 8, 20, MilTheme_Gold());
  for (int i = 0; i < page->lines; i++, at += kRowHeight) DrawRow(f, i, x + kPad, at, s->inner);
  if (page->more_below) DrawArrow(p, x + s->w - 16, y + s->h - 26, kMilIcon_Down);
}

static void DrawList(MilFrame *f) {
  enum { kReplies = 480 };
  const ListSize s = Measure(f, true);
  const float x = f->view_x + f->margin * 1.5f, y = fmaxf(f->view_y + f->view_h - 18 - s.h, 12), beside = x + s.w + 16;
  DrawRows(f, &s, x, y);
  if (f->page->asks) {
    DrawAnswers(f, y + s.h);
    return;
  }
  const float replies = Replies(f, 0, 0, kReplies, false);
  if (replies > 0) Replies(f, beside, y + s.h - replies, kReplies, true);
  else DrawDetails(f, beside, y + s.h);
}

/* The sheet of a demon is too much for a second screen that has the list: it goes over the view. */
static void DrawChosenDemon(MilFrame *f) {
  enum { kWidth = 700 };
  const MilWords *words = g_mil_config.descriptions && !f->page->asks ? MilUi_Chosen(f->page) : NULL;
  if (words && words->thing == kMilThing_Demon && MilDemon_Owned(words->number))
    DrawDemon(f, words->number, f->view_x + f->view_w - f->margin - kWidth, f->view_y + f->view_h - 18, kWidth);
}

/* ---- The same on a screen of its own ---- The message stays with the view. */

enum { kThumb = 62, kThumbEdge = 14, kAnswers = 2, kThumbs = kAnswers * kThumb + 2 * kThumbEdge, kBetween = 10 };

/* The pages of their own have the game's list on them, in a form of theirs. */
static bool HasList(const MilFrame *f) { return f->plain && f->page->window && f->page->lines; }

bool MilUi_OpenList(MilFrame *f, float *w, float *h) {
  const MilPage *page = f->page;
  if (!HasList(f) && !page->asks) return false;
  *w = *h = 0;
  if (HasList(f)) {
    const ListSize s = Measure(f, false);
    *w = s.w, *h = s.h;
  }
  if (page->asks) *h += kThumbs + (*h > 0 ? kBetween : 0);
  if (!HasList(f)) *w = f->paint.width - 28;
  return true;
}

/* YES and NO, as wide as there is room and each high enough for a thumb. */
static int DrawThumbs(MilFrame *f, float x, float bottom, MilTapArea *areas, int most) {
  static const char *const kWords[kAnswers] = {"Yes", "No"};
  MilPaint *p = &f->paint;
  float w = p->width - 28, y = bottom - kThumbs + kThumbEdge;
  if (HasList(f)) w = Measure(f, false).w;
  MilUi_Box(p, kMilBox_Window, x, bottom - kThumbs, w, kThumbs, MilTheme_Edge());
  for (int i = 0; i < kAnswers; i++, y += kThumb) {
    if (i == f->page->answer) MilUi_Cursor(p, x + kThumbEdge, y, w - 2 * kThumbEdge, kThumb - 4);
    MilPaint_Text(p, kMilFace_Text, kTextSize, x + kThumbEdge + 24, y + 7, kMilAlign_Left, MilTheme_Text(), kWords[i]);
    MilUi_AnswerChip(p, i, x + w - kThumbEdge - 10, y + 12);
    if (i < most) areas[i] = (MilTapArea){x, y, w, kThumb, {kMilTap_Answer, i, -1, -1}, true};
  }
  return most < kAnswers ? most : kAnswers;
}

int MilUi_DrawOpenList(MilFrame *f, float x, float bottom, MilTapArea *areas, int most) {
  const MilPage *page = f->page;
  int count = 0;
  if (page->asks) count = DrawThumbs(f, x, bottom, areas, most), bottom -= kThumbs + kBetween;
  if (!HasList(f)) return count;
  const ListSize s = Measure(f, false);
  const float y = bottom - s.h, column = s.inner / (float)(page->right - page->left + 1);
  DrawRows(f, &s, x, y);
  if (page->cursor_line < 0 || page->asks) return count;
  for (int i = 0; i < page->lines; i++) {
    const MilLine *line = &page->line[i];
    const float top = y + kPad - 10 + (float)i * kRowHeight;
    MilTapArea t = {x, top, s.w, kRowHeight, {kMilTap_Row, i, -1, -1}, false};
    /* What stands beside each other can each be chosen, with the figures behind it. */
    for (int k = 0; k < line->count; k++) {
      const MilWords *piece = &line->piece[k];
      if (piece->figures) continue;
      const float from = x + kPad + (float)(piece->first - page->left) * column;
      if (t.tap.first >= 0 && count < most) areas[count++] = (MilTapArea){t.x, top, from - t.x, kRowHeight, t.tap, false};
      if (t.tap.first >= 0) t.x = from, t.w = x + s.w - from;
      t.tap.first = piece->first, t.tap.last = piece->last;
    }
    if (count < most) areas[count++] = t;
  }
  return count;
}

float MilUi_OpenListDetails(MilFrame *f, float x, float y, float w, bool paint) {
  if (!HasList(f) || f->page->asks) return 0;
  const float replies = Replies(f, x, y, w, paint);
  if (replies > 0) return replies;
  const MilWords *words = g_mil_config.descriptions ? MilUi_Chosen(f->page) : NULL;
  return words && words->thing != kMilThing_Demon ? Told(f, words, x, y, w, paint) : 0;
}

void MilUi_Windows(MilFrame *f) {
  const bool list = f->page->window && f->page->lines, lower = MilLower_IsOn() && f->plain;
  if (!f->page->box || MilBattle_Commanded() >= 0) MilUi_ForgetMessages();
  if (list && lower) DrawChosenDemon(f);
  if (list && !lower) DrawList(f);
  /* Tall enemies reach down to the edge of the view: no gap there, or their last lines show in it. */
  else if (f->page->box) MilUi_Message(f, f->view_y + f->view_h - (IsFight() ? 0 : 18));
}
