/* The game's processor registers on Android. Elsewhere each is a thread-local variable of its own. An app's code is a
 * library loaded late, where every thread-local variable a function touches costs a call to find it. Here they are one
 * structure per thread, and its address is kept in the slot Android's C library leaves to apps (TLS_SLOT_APP, number 2,
 * Android 10 and up): two instructions, which the compiler does once a function. The structure also carries the
 * registers' own names (android/src/regs.c), so the toolkit's files use the same memory without being changed.
 *
 * cmake/android.cmake puts this into the build's copy of the generated recomp_types.h in place of its declarations. */
#ifndef HITZ_RECOMP_REGS_H
#define HITZ_RECOMP_REGS_H
#include <stdint.h>
typedef struct HitzRegs {
    uint32_t r_eax, r_ecx, r_edx, r_esp, r_ebx, r_esi, r_edi, r_ebp, r_seh_ebp, r_eflags, r_mxcsr;
    int32_t r_df, r_fp_top, r_fp_cmp;
    uint16_t r_fp_control_word, r_fp_cc;
    uint32_t r_pad;
    double r_fp_stack[8];
    uint32_t r_xmm[8][4];
    uint64_t r_mm[8];
} __attribute__((aligned(64))) HitzRegs;
HitzRegs *hitz_regs_init(void) __attribute__((const, cold));    /* this thread's, put into the slot on first use */
static inline __attribute__((always_inline)) HitzRegs *hitz_regs(void)
{
    HitzRegs *r;
#if defined(__aarch64__)
    __asm__("mrs %0, tpidr_el0\n\tldr %0, [%0, #16]" : "=r"(r));
#elif defined(__x86_64__)                                       /* the emulator */
    __asm__("movq %%fs:16, %0" : "=r"(r));
#else
#error "64-bit Android only"
#endif
    return __builtin_expect(r != 0, 1) ? r : hitz_regs_init();
}
#define g_eax (hitz_regs()->r_eax)
#define g_ecx (hitz_regs()->r_ecx)
#define g_edx (hitz_regs()->r_edx)
#define g_esp (hitz_regs()->r_esp)
#define g_ebx (hitz_regs()->r_ebx)
#define g_esi (hitz_regs()->r_esi)
#define g_edi (hitz_regs()->r_edi)
#define g_ebp (hitz_regs()->r_ebp)
#define g_seh_ebp (hitz_regs()->r_seh_ebp)
#define g_eflags (hitz_regs()->r_eflags)
#define g_mxcsr (hitz_regs()->r_mxcsr)
#define g_df (hitz_regs()->r_df)
#define g_fp_top (hitz_regs()->r_fp_top)
#define g_fp_cmp (hitz_regs()->r_fp_cmp)
#define g_fp_control_word (hitz_regs()->r_fp_control_word)
#define g_fp_cc (hitz_regs()->r_fp_cc)
#define g_fp_stack (hitz_regs()->r_fp_stack)
#define HITZ_XMM(n) (*(RecompXmm *)(void *)hitz_regs()->r_xmm[n])
#define HITZ_MM(n) (*(RecompMmx *)(void *)&hitz_regs()->r_mm[n])
#define g_xmm0 HITZ_XMM(0)
#define g_xmm1 HITZ_XMM(1)
#define g_xmm2 HITZ_XMM(2)
#define g_xmm3 HITZ_XMM(3)
#define g_xmm4 HITZ_XMM(4)
#define g_xmm5 HITZ_XMM(5)
#define g_xmm6 HITZ_XMM(6)
#define g_xmm7 HITZ_XMM(7)
#define g_mm0 HITZ_MM(0)
#define g_mm1 HITZ_MM(1)
#define g_mm2 HITZ_MM(2)
#define g_mm3 HITZ_MM(3)
#define g_mm4 HITZ_MM(4)
#define g_mm5 HITZ_MM(5)
#define g_mm6 HITZ_MM(6)
#define g_mm7 HITZ_MM(7)
#endif
