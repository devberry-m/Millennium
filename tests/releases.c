/* The translation of src/rom/release.c, for tests/test_releases.py: reads "RELEASE ADDRESS" and "message RELEASE NUMBER"
 * and answers with what the functions make of them. */
#include <stdio.h>
#include <string.h>

#include "common_rtl.h"
#include "rom/release.h"

uint8 *RomPtr(uint32_t address) { return (void)address, NULL; }

int main(void) {
  char line[64];
  while (fgets(line, sizeof(line), stdin)) {
    int release, number;
    unsigned address;
    if (sscanf(line, "message %d %x", &release, &address) == 2) {
      MilRelease_Set(release);
      const int parts = MilRelease_MessageParts((int)address, &number);
      printf("%X %d", (unsigned)number, parts);
      for (int i = 0; i < parts; i++) {
        int first = number + i, part;
        MilRelease_FirstMessage(&first, &part);
        printf(" %X.%d", (unsigned)first, part);
      }
      puts("");
    } else if (sscanf(line, "%d %x", &release, &address) == 2) {
      MilRelease_Set(release);
      const uint32_t here = MilRelease_At(address);
      printf("%06X %06X %06X\n", (unsigned)here, (unsigned)MilRelease_First(here), (unsigned)MilRelease_First(address));
    } else {
      return 2;
    }
  }
  return 0;
}
