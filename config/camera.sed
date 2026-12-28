# The wide view: camera_lens() in src/recomp_manual.c.
s#PUSH32(esp, 0x\(0001A018\|000CF46E\|000CF5CD\)u); RECOMP_ABI_CALL(0x000DF850u, sub_000DF850);#PUSH32(esp, 0x\1u); { extern void camera_lens(void); RECOMP_ABI_CALL(0x000DF850u, camera_lens); }#
