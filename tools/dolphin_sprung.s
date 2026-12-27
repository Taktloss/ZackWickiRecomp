# Stufensprung fuer Dolphin: Einschub am Anfang des Stufenschritts 0x801BB578 (r3 = Spielobjekt).
# Gleiche Aufrufe wie ServiceZack in engine/wiicompiled/runtime/src/hle/debug_rooms.cpp. AREA und NUM setzt tools/dolphin_lauf.sh.
    stwu 1,-0x40(1)
    mflr 0
    stw 0,0x44(1)
    stw 3,0x10(1)
    stw 4,0x14(1)
    stw 5,0x18(1)
    stw 31,0x1C(1)
    mr 31,3
    lwz 0,0x23C0(31)
    cmpwi 0,AREA
    bne 1f
    lwz 0,0x23C4(31)
    cmpwi 0,NUM
    beq 2f
1:  lis 3,0x805D
    ori 3,3,0x4C00
    li 4,1
    lis 12,0x8022
    ori 12,12,0xB268
    mtctr 12
    bctrl
    mr 3,31
    lis 12,0x801C
    ori 12,12,0x07F4
    mtctr 12
    bctrl
    li 0,AREA
    stw 0,0x23C0(31)
    li 0,NUM
    stw 0,0x23C4(31)
    mr 3,31
    lis 12,0x801C
    ori 12,12,0x106C
    mtctr 12
    bctrl
    addi 3,31,0x10
    addi 4,31,0x23F4
    lis 12,0x801B
    ori 12,12,0xAE64
    mtctr 12
    bctrl
    li 0,0
    stb 0,0x23EC(31)
    mr 3,31
    lis 4,0x804B
    ori 4,4,0xCB14
    lis 12,0x801B
    ori 12,12,0xA338
    mtctr 12
    bctrl
    lwz 0,0x44(1)
    lwz 31,0x1C(1)
    addi 1,1,0x40
    mtlr 0
    blr
2:  lwz 0,0x44(1)
    lwz 3,0x10(1)
    lwz 4,0x14(1)
    lwz 5,0x18(1)
    lwz 31,0x1C(1)
    addi 1,1,0x40
    mtlr 0
