# DirectSound's worker takes the one-CPU gate: dsound_worker() in src/recomp_manual.c.
s|RECOMP_ABI_CALL(0x0018691Bu, sub_0018691B);|{ extern void dsound_worker(void); RECOMP_ABI_CALL(0x0018691Bu, dsound_worker); }|
