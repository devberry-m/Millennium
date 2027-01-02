#pragma once

/* The player's status on Discord, if they want one (DiscordStatus in millennium.ini). This only talks to the Discord
 * program on the same computer, through the socket or pipe it opens for games, and never to the internet. Without
 * MILLENNIUM_DISCORD_APPLICATION, the number of an application registered with Discord, there is no such setting. */

struct MilPresence;
/* Whenever it may have changed. Most calls do nothing. */
void MilDiscord_Show(const struct MilPresence *presence);
void MilDiscord_Quit(void);
