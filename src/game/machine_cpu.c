/* The framework's interpreter once more, under other names. It keeps a few things in variables of its own from one
 * instruction to the next, so the processor that runs the game cannot share it with machines on another thread. */
#define interp816_init machine816_init
#define interp816_free machine816_free
#define interp816_reset machine816_reset
#define interp816_runOpcode machine816_runOpcode
#define interp816_getFlags machine816_getFlags
#define interp816_setFlags machine816_setFlags
#define interp816_saveload machine816_saveload
#define interp816_set_operand_override machine816_set_operand_override
#define interp816_set_idle_handler machine816_set_idle_handler
#define interp816_set_brk_hook_enabled machine816_set_brk_hook_enabled
#define interp816_dump_ring machine816_dump_ring
#define interp816_insns_total machine816_insns_total
#define interp816_cycles_total machine816_cycles_total
#define interp816_account machine816_account
#define interp816_domain_cycles machine816_domain_cycles
#define interp816_domain_insns machine816_domain_insns
#define interp816_page_cycles machine816_page_cycles
#define interp816_page_insns machine816_page_insns
#define interp816_page_count machine816_page_count
#define interp816_perf_dump machine816_perf_dump
#define interp816_opcode_hist_dump machine816_opcode_hist_dump
#define s_interp816_opcodes_run machine816_opcodes_run
#define g_interp816_cur_pc machine816_cur_pc
#define snesrecomp_host_now_ns machine816_host_now_ns

#include "snes/interp816.c" /* NOLINT(bugprone-suspicious-include) */
