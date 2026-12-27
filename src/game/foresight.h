#pragma once
#include <stdbool.h>

/* Where an answer leads. The game's own code plays the scene on ahead, on a copy, as if the player had answered and
 * then pressed A, once for every way of answering the questions that follow. What luck decides is played several times.
 * The game itself is not touched. */

/* How a talk with a demon ends: the game's own numbers ($03F5, told apart at $3B:8DF4). */
typedef enum MilTalkEnd {
  kMilTalk_Nothing, kMilTalk_PartyLeaves, kMilTalk_SomeFlee, kMilTalk_Leaves, kMilTalk_Flees, kMilTalk_CallsAnother,
  kMilTalk_Joins, kMilTalk_Obeys, kMilTalk_WantsToFight, kMilTalk_Attacks, kMilTalk_CaughtOffGuard, kMilTalk_Ends,
  kMilTalk_AsksOn = kMilTalk_Ends, /* there is another question first */
  kMilTalk_Kinds,
} MilTalkEnd;

enum { kMilMostAnswers = 4 };

typedef struct MilProspect {
  /* Alignment, in 1/256 points: below 0 toward Law, above toward Chaos. */
  int now;           /* before the next question, if there is one */
  int least, most;   /* in the end, by what is answered later */
  bool certain;      /* false if luck has a part in it */
  bool locks;        /* no scene will move it any more */
  /* Talks: */
  bool talk;
  int next[kMilTalk_Kinds]; /* what comes of it at once, as shares of 100 */
  int joins;                /* the chance that it joins, of 100, if the later answers are as good as they can be */
} MilProspect;

/* Goes on with the work; call it once for every frame. */
void MilForesight_Update(void);
void MilForesight_Forget(void);
/* For the question that is on the screen: 0 is yes and 1 no, or the entries of a list in a talk. False if there is none, or it is not known yet. */
bool MilForesight_Answer(int answer, MilProspect *out);
/* For talking to the demons that are being fought, while the game waits for a command. */
bool MilForesight_Talk(MilProspect *out);
bool MilForesight_TalkDemon(int demon, MilProspect *out);
