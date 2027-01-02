/* A fusion that could not be worked out is no result at all, and no random one. tests/test_fusion.py builds and runs this. */
#include <stdio.h>
#include <stdlib.h>

#include "game/fusion.c"

uint8_t g_ram[0x20000];
static uint8_t s_memory[0x20000];

uint8_t *MilAsk_Memory(void) { return s_memory; }
uint8_t *MilAsk_Begin(void) { return s_memory; }
bool MilAsk_Call(uint32_t routine, uint16_t a, uint16_t x, bool *carry) {
  (void)routine, (void)a, (void)x, (void)carry;
  return false; /* as if the copy of the processor could not be made, or had run for too long */
}
/* No question gets as far as these. */
uint8_t *MilRom(uint32_t address) { (void)address; abort(); }
int MilDemon_Stock(int *out) { (void)out; abort(); }
uint32_t MilRelease_First(uint32_t address) { (void)address; abort(); }
uint32_t MilGameState_WaitsAt(void) { abort(); }

/* Leaves ones where the next function has its variables, so that one without a value reads as true. */
static void Litter(void) {
  volatile uint8_t ones[4096];
  for (size_t i = 0; i < sizeof(ones); i++) ones[i] = 1;
}

int main(void) {
  MilFusion made;
  Litter();
  const bool any = MilFusion_Make(1, 2, -1, &made);
  if (any || made.luck || made.demon != -1) return puts("a result without an answer"), 1;
  return 0;
}
