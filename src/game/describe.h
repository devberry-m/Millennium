#pragma once
#include <stdbool.h>
#include <stddef.h>

/* Words about items and skills: a sentence of translations/en/descriptions.txt or what the game itself tells of them when
 * asked to explain, and a line of facts from its tables. In UTF-8, for the middle dot between facts. */

enum { kMilItems = 256, kMilSkills = 0xA0, kMilFirstUsable = 0xD0 /* items before it are worn or wielded */ };

/* False if there are none. */
bool MilDescribe_Item(int item, char *out, size_t size);
bool MilDescribe_Skill(int skill, char *out, size_t size);

/* Such as "Sword · Attack 38 · Accuracy 12 · Strength +2 · men only". Whole facts are left out at the end if `size` is
 * too small; 200 bytes hold them all. */
void MilDescribe_ItemFacts(int item, char *out, size_t size);
void MilDescribe_SkillFacts(int skill, char *out, size_t size);

/* Meant for enemies. */
bool MilDescribe_IsAttack(int skill);
/* What using it takes: MP, or HP for blows, which cost a part of the user's most HP. That part in percent is the result if
 * `most_hp` is 0. */
int MilDescribe_Cost(int skill, int most_hp, bool *in_hp);
/* Fire, Ice and so on, or NULL. */
const char *MilDescribe_Kind(int skill);
/* The same by its number, from 0 to 14. */
const char *MilDescribe_KindName(int kind);

/* The game's page of explanation that is on the screen, by the messages its box holds: a table of names and figures.
 * False if they are not from one. */
bool MilDescribe_Page(const int *messages, int count, char *out, size_t size);
