/* A thread's copy of the game's registers (include/recomp_regs.h), and each register under its own name in the same
 * memory, for the files that declare them one by one. */
#include "recomp_regs.h"
#include <stddef.h>
__thread HitzRegs hitz_regs_block = { .r_eflags = 0x202u, .r_mxcsr = 0x1F80u, .r_fp_control_word = 0x037Fu, .r_fp_cc = 0x4000u };
#define NAME(name, at) __asm__(".globl " name "\n.type " name ", %tls_object\n.set " name ", hitz_regs_block + " #at "\n")
#define AT(field, at) _Static_assert(offsetof(HitzRegs, field) == at, #field)
AT(r_fp_cmp, 52); AT(r_fp_control_word, 56); AT(r_fp_stack, 64); AT(r_xmm, 128); AT(r_mm, 256);
NAME("g_eax", 0);
NAME("g_ecx", 4);
NAME("g_edx", 8);
NAME("g_esp", 12);
NAME("g_ebx", 16);
NAME("g_esi", 20);
NAME("g_edi", 24);
NAME("g_ebp", 28);
NAME("g_seh_ebp", 32);
NAME("g_eflags", 36);
NAME("g_mxcsr", 40);
NAME("g_df", 44);
NAME("g_fp_top", 48);
NAME("g_fp_cmp", 52);
NAME("g_fp_control_word", 56);
NAME("g_fp_cc", 58);
NAME("g_fp_stack", 64);
NAME("g_xmm0", 128);
NAME("g_xmm1", 144);
NAME("g_xmm2", 160);
NAME("g_xmm3", 176);
NAME("g_xmm4", 192);
NAME("g_xmm5", 208);
NAME("g_xmm6", 224);
NAME("g_xmm7", 240);
NAME("g_mm0", 256);
NAME("g_mm1", 264);
NAME("g_mm2", 272);
NAME("g_mm3", 280);
NAME("g_mm4", 288);
NAME("g_mm5", 296);
NAME("g_mm6", 304);
NAME("g_mm7", 312);

HitzRegs *hitz_regs_init(void)
{
    HitzRegs *r = &hitz_regs_block;
#if defined(__aarch64__)
    void **tp;
    __asm__("mrs %0, tpidr_el0" : "=r"(tp));
    ((HitzRegs *volatile *)tp)[2] = r;
#else
    __asm__ volatile("movq %0, %%fs:16" : : "r"(r) : "memory");
#endif
    return r;
}
