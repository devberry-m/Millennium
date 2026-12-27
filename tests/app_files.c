/* Checks src/ui/app_files.c outside of the app. tests/test_app_files.py builds and runs it. */
#include <stdio.h>
#include <string.h>

#include "ui/app_files.h"

static int s_failures, s_writes, s_works;
static int Write(void) { return s_writes++, s_works; }
static void Check(const char *what, int good) {
  if (!good) s_failures++, printf("FAIL %s\n", what);
}
static void Path(const char *title, const char *ending, const char *want) {
  char path[256];
  MilAppFiles_Path(path, sizeof(path), "/data", title, ending);
  if (strcmp(path, want)) s_failures++, printf("FAIL %s: %s\n", title ? title : "no title", path);
}

int main(void) {
  Path("Aeon Genesis patch 1.00", ".ips", "/data/chosen/aeon-genesis-patch-1-00.ips");
  Path("A Friendly Irin's improvements 1.09", ".ips", "/data/chosen/a-friendly-irin-s-improvements-1-09.ips");
  Path("Select game file", "", "/data/chosen/select-game-file");
  Path("../../etc", ".zip", "/data/chosen/etc.zip");
  Path(NULL, ".zip", "/data/chosen/file.zip");
  Path("...", ".sfc", "/data/chosen/file.sfc");
  char small[12], title[400];
  MilAppFiles_Path(small, sizeof(small), "/data", "A long name", ".ips");
  Check("a path that is cut short ends", strlen(small) == sizeof(small) - 1);
  memset(title, 'x', sizeof(title)), title[sizeof(title) - 1] = 0;
  char path[256];
  MilAppFiles_Path(path, sizeof(path), "/data", title, ".ips");
  Check("a long title keeps the ending", !strcmp(path + strlen(path) - 4, ".ips"));

  uint8_t saves[64] = {0};
#define PICTURES(n) for (int i = 0; i < (n); i++) MilAppFiles_KeepSaves(saves, sizeof(saves), Write)
  PICTURES(100);
  Check("nothing has changed", s_writes == 0);
  s_works = 1, saves[3] = 1;
  PICTURES(100);
  Check("a change is written once", s_writes == 1);
  s_works = 0, saves[3] = 2;
  PICTURES(100);
  Check("a write fails", s_writes == 2);
  s_works = 1;
  PICTURES(400);
  Check("it is tried again without a change", s_writes == 3);
  PICTURES(1000);
  Check("and then no more", s_writes == 3);
  printf("%d failures\n", s_failures);
  return s_failures != 0;
}
