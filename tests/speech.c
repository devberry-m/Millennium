/* Build once as libspeechd and once as a client. The service becomes available on the second attempt, and takes a moment
 * for each. */
#include <stdio.h>
#include <unistd.h>

#ifdef TEST_SERVICE
void *spd_open(const char *client, const char *connection, const char *user, int mode) {
  static int calls;
  (void)client, (void)connection, (void)user, (void)mode;
  usleep(50000);
  if (++calls > 1) return &calls;
  puts("unavailable");
  fflush(stdout);
  return NULL;
}

int spd_say(void *connection, int priority, const char *text) {
  (void)connection, (void)priority;
  puts(text);
  fflush(stdout);
  return 0;
}

int spd_cancel(void *connection) { (void)connection; return 0; }
#else
#include "config/runtime_config.h"
#include "ui/speech.h"

MilRuntimeConfig g_mil_config;

/* Switches speech on and off while the service is still being asked, and last of all off. */
static int Switch(void) {
  for (int i = 0; i < 300; i++) {
    g_mil_config.speech = i % 3 != 2;
    MilSpeech_Say(i % 3 ? "never" : "");
    usleep(1000);
  }
  g_mil_config.speech = 1, MilSpeech_Say("last");
  g_mil_config.speech = 0, MilSpeech_Say("");
  usleep(200000); /* what was on its way is through by now */
  puts("off");
  fflush(stdout);
  usleep(2500000); /* longer than the pause between two tries */
  return 0;
}

int main(int argc, char **argv) {
  (void)argv;
  if (argc > 1) return Switch();
  g_mil_config.speech = 1;
  MilSpeech_Say("current phrase");
  /* The test ends as soon as the service has spoken. */
  while (getchar() != EOF) {}
  return 0;
}
#endif
