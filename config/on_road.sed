# The cars look for the road only while the race moves: nfs_on_road() in src/recomp_manual.c picks the touch layout by it.
s#PUSH32(esp, 0x0003ADC9u); RECOMP_ABI_CALL#{ extern void nfs_on_road(void); nfs_on_road(); } PUSH32(esp, 0x0003ADC9u); RECOMP_ABI_CALL#
