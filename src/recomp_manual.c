/**
 * Manual function overrides and ICALL diagnostics
 *
 * This file provides:
 *   - recomp_lookup_manual()  : intercept specific Xbox VAs with hand-written code
 *   - recomp_icall_fail_log() : log when an indirect call target can't be resolved
 *   - ICALL trace ring buffer  : globals used by the RECOMP_ICALL macro
 *
 * The recomp pipeline generates an auto-dispatch table (recomp_lookup) that
 * resolves most function addresses. recomp_lookup_manual() is called FIRST,
 * giving you a chance to override any function with a custom implementation.
 *
 * Common reasons to add manual overrides:
 *   - Trace a function to understand call flow (wrap the generated version)
 *   - Fix a function the lifter translated incorrectly
 *   - Stub out a function that crashes (return early, set eax to a safe value)
 *   - Redirect a function to a native implementation (e.g., skip CRT init)
 *   - Intercept D3D/audio calls for custom rendering or sound
 */

#include <stdlib.h>
#include <stdio.h>
#include <execinfo.h>
#include "recomp_env.h"
#include "recomp_types.h"
#include <stdint.h>
#include <stddef.h>   /* ptrdiff_t */

/* ── ICALL trace ring buffer ───────────────────────────────── */

/*
 * These globals are written by the RECOMP_ICALL macro (defined in
 * recomp_types.h) every time an indirect call is dispatched. When a
 * crash occurs, the VEH handler or recomp_icall_fail_log() can dump
 * the last 16 call targets to help you trace what happened.
 *
 * The runtime owns them: xbox_kernel defines all three in
 * src/kernel/xbox_memory_layout.c, and recomp_types.h declares them extern.
 * Declare, do not define -- a definition here as well is a duplicate symbol,
 * and a project copied from this template failed to link on all three:
 *
 *   xbox_memory_layout.obj : error LNK2005: g_icall_count already defined
 *                            in recomp_manual.obj
 */
extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;

typedef void (*recomp_func_t)(void);

/* ── Register state (defined in xbox_memory_layout.c) ──────── */

extern ptrdiff_t g_xbox_mem_offset;

/* Functions translated after the full run (config/extra_functions.py); absent after a clean regeneration. */
extern void (*recomp_lookup_extra(uint32_t va))(void) __attribute__((weak));

/* ── Manual function overrides ─────────────────────────────── */

/* Microsoft's exp jumps through a table into code that shares the caller's stack frame, which the lifter leaves out.
 * The C library's version stands in for the table's entries: x is st(0), the result goes there. The caller's error
 * byte stays 0, no error. */
#include <math.h>
static void crt_exp(void) { fp_top() = exp(fp_top()); g_esp += 4; }
static void crt_same(void) { g_esp += 4; }

/* Called through config/on_road.sed each time a car looks for the road under it: not in the menus or the pause, so it
 * picks the touch layout (src/main.c). */
#include <time.h>
static volatile time_t s_step_s; static volatile long s_step_ns;
void nfs_on_road(void)
{
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    s_step_s = t.tv_sec; s_step_ns = t.tv_nsec;
}
int nfs_driving(void)
{
    static int was = -1;
    struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t);
    int on = (t.tv_sec - s_step_s) * 1000 + (t.tv_nsec - s_step_ns) / 1000000 < 300;
    if (on != was) fprintf(stderr, "[TOUCH] %s layout\n", on ? "driving" : "menu");
    return was = on;
}

recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{
    switch (xbox_va) {
    case 0x0014EEF5u: case 0x0014F1E9u: case 0x0014F025u: return crt_exp;   /* the table at 0x001FED9A: x, 0, infinite */
    case 0x0014F1EEu: return crt_same;              /* a NaN */
    default: return recomp_lookup_extra ? (recomp_func_t)recomp_lookup_extra(xbox_va) : NULL;
    }
}

/* EAGL's camera lens (horizontal angle in degrees, aspect, near, far; ecx: the camera), called through config/camera.sed.
 * The game knows 4:3 only; on a 16:9 screen the angle and the aspect both grow by 4/3 of the width, and the projection
 * and the culling planes the game makes from them follow. The reflections' square camera is not in the list. */
extern void sub_000DF850(void);
void camera_lens(void)
{
    static int wide = -1;
    uint32_t a = g_esp + 4;

    if (wide < 0) {
        const char *e = recomp_env(RENV_DISPLAY_WIDESCREEN);
        wide = e && *e == '1';
    }
    if (wide) {
        const float half = 3.14159265f / 360;
        MEMF(a) = atanf(tanf(MEMF(a) * half) * (4.0f / 3)) / half;
        MEMF(a + 4) *= 4.0f / 3;
    }
    sub_000DF850();
}

/* Called through config/autopilot.sed where a race makes the human's driver object (ecx: its memory; proto, 1). With
 * NFS_AUTOPILOT=1 the object is an AI racer's instead: both have one base, so the camera, the dials and the results
 * stay the player's while the game's own opponent code drives. */
extern void sub_000A2340(void), sub_0009E010(void), sub_000CB2D0(void), sub_00091D50(void);
extern recomp_func_t recomp_lookup(uint32_t xbox_va);
void player_new(void)
{
    const char *e = getenv("NFS_AUTOPILOT");
    uint32_t it, item, proto;

    if (!e || *e != '1') {
        sub_000A2340();
        return;
    }
    g_esp -= 12; it = g_esp;                                    /* the walk over AIRacers.ini's entities of one type */
    MEM32(it) = 0; MEM32(it + 4) = 0x231058u; MEM32(it + 8) = 0;  /* 0: Racer */
    g_ecx = it; PUSH32(g_esp, 0); sub_00091D50();
    item = g_eax;
    g_ecx = item; PUSH32(g_esp, 0); recomp_lookup(MEM32(MEM32(item) + 8))();
    proto = g_eax;
    PUSH32(g_esp, 0x2F8u); PUSH32(g_esp, 0); sub_000CB2D0(); g_esp += 4;
    g_ecx = g_eax; g_esp = it + 12;
    MEM32(g_esp + 4) = proto;
    fprintf(stderr, "[AUTOPILOT] racer %08X from %08X\n", g_ecx, proto);
    sub_0009E010();
}

/* ── ICALL failure logging ─────────────────────────────────── */

/*
 * Called when RECOMP_ICALL cannot resolve a target address.
 * This usually means one of:
 *   - A vtable dispatch to an address not in the dispatch table
 *   - A function pointer loaded from uninitialized or corrupt memory
 *   - A kernel thunk address that the bridge doesn't handle
 *
 * During early bring-up you will see many of these. Most are harmless
 * (the ICALL macro pops the dummy return address and continues).
 * Focus on the ones that cause crashes or incorrect behavior.
 */
void recomp_icall_fail_log(uint32_t va)
{
    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n",
            va, (unsigned long long)g_icall_count);

    /* Dump last 16 call targets from the ring buffer */
    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        int idx = (g_icall_trace_idx - 16 + i) & 15;
        if (g_icall_trace[idx])
            fprintf(stderr, "    [%2d] 0x%08X\n", i, g_icall_trace[idx]);
    }
    fflush(stderr);
    {
        static int traces;
        void *pc[16];
        if (traces++ < 4) {             /* who: the functions' own names, from -rdynamic */
            fprintf(stderr, "  guest esp %08X: %08X %08X %08X %08X\n", g_esp, MEM32(g_esp), MEM32(g_esp + 4),
                    MEM32(g_esp + 8), MEM32(g_esp + 12));
            fflush(stderr);
            backtrace_symbols_fd(pc, backtrace(pc, 16), 2);
        }
    }
}

/* An indirect call whose target is not code: a null or wild function pointer.
 *
 * Skipping these is right -- calling a data address is worse -- but skipping
 * them *silently* is not. They almost always arrive inside a loop, so the
 * symptom is a hang with no output rather than a diagnosable null vtable call.
 *
 * Rate-limited per address: a spin can produce millions of these, and the
 * useful information is which addresses occur, not how often.
 */
void recomp_icall_not_code_log(uint32_t va)
{
    enum { SLOTS = 16 };
    static uint32_t seen[SLOTS];
    static uint64_t hits[SLOTS];
    static int count;
    int i;

    for (i = 0; i < count; i++)
        if (seen[i] == va)
            break;
    if (i == count) {
        if (count == SLOTS)
            return;
        seen[count] = va;
        hits[count] = 0;
        count++;
    }
    hits[i]++;
    /* Report at 1, 10, 100, 1000 ... rather than once. A single line says a
     * wild pointer was skipped; the progression says it is being skipped in a
     * loop, which is the difference between a curiosity and the reason the
     * title is hung. */
    {
        uint64_t n = hits[i];
        while (n >= 10 && n % 10 == 0)
            n /= 10;
        if (n != 1)
            return;
    }
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) "
                    "(null or wild function pointer, at call #%llu)\n",
            va, (unsigned long long)hits[i],
            (unsigned long long)g_icall_count);
    fflush(stderr);
}

/* ── Untranslated instructions ───────────────────────────────────────────
 *
 * The lifter emits RECOMP_UNIMPL(text, va) at every instruction it has no
 * translation for, in place of the bare comment it used to leave. The
 * instruction is still a no-op; this only stops the omission being silent.
 * RECOMP_UNIMPL_TRAP=1 aborts at the first hit, at the guest address of the
 * cause rather than wherever the damage surfaces. */
#include <stdlib.h>

void recomp_unimpl(const char *text, uint32_t va)
{
    static int printed;
    const char *trap = recomp_env(RENV_UNIMPL_TRAP);
    int stop = trap && *trap && *trap != '0';

    if (printed < 50 || stop) {
        printed++;
        fprintf(stderr,
                "[UNIMPL] untranslated instruction REACHED: `%s` at 0x%08X"
                " (a no-op; set RECOMP_DEBUG=unimpl_trap to stop here)\n",
                text, va);
        fflush(stderr);
    }
    if (stop) abort();
}

#include <string.h>

/* Every thread starts with its x87 stack empty (recomp_regs.h). */
#include <errno.h>
#include <pthread.h>
struct start { void *(*fn)(void *); void *arg; };
static void *thread_start(void *p)
{
    struct start s = *(struct start *)p;

    free(p);
    recomp_fp_init();
    return s.fn(s.arg);
}

extern int __real_pthread_create(pthread_t *, const pthread_attr_t *, void *(*)(void *), void *);
int __wrap_pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*fn)(void *), void *arg)
{
    struct start *s = malloc(sizeof *s);
    int e;

    if (!s)
        return EAGAIN;
    *s = (struct start){ fn, arg };
    if ((e = __real_pthread_create(t, a, thread_start, s)))
        free(s);
    return e;
}

__attribute__((constructor)) static void main_thread_start(void) { recomp_fp_init(); }

/* DirectSound's worker (called from 0x00186E5C, config/dsound_worker.sed). It walks the lists of voices to update and
 * to free without the lock its other code takes: on the console it is the more urgent thread of one CPU, so no one can
 * be half way through deleting a voice. Here the game's thread can, and the worker called into a destroyed one. */
extern void sub_0018691B(void);
void xbox_DispatchGateEnter(void);
void xbox_DispatchGateLeave(void);
void dsound_worker(void)
{
    xbox_DispatchGateEnter();
    sub_0018691B();
    xbox_DispatchGateLeave();
}
