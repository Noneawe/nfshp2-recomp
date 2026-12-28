# NFS_AUTOPILOT=1: the game's racer drives the player's car. player_new() in src/recomp_manual.c.
s#PUSH32(esp, 0x000A3649u); RECOMP_ABI_CALL(0x000A2340u, sub_000A2340);#PUSH32(esp, 0x000A3649u); { extern void player_new(void); RECOMP_ABI_CALL(0x000A2340u, player_new); }#
