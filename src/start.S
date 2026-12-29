| NORRSKEN - startup, interrupts and fast drawing routines (68000)
    .text
    .globl _start
_start:
    move.l  4(%sp),%a5              | basepage
    move.l  12(%a5),%d0             | text
    add.l   20(%a5),%d0             | data
    add.l   28(%a5),%d0             | bss
    add.l   #0x100,%d0
    lea     stack_top,%sp
    move.l  %d0,-(%sp)              | Mshrink
    move.l  %a5,-(%sp)
    clr.w   -(%sp)
    move.w  #0x4a,-(%sp)
    trap    #1
    lea     12(%sp),%sp
    clr.l   -(%sp)                  | Super(0)
    move.w  #0x20,-(%sp)
    trap    #1
    addq.l  #6,%sp
    move.l  %d0,old_ssp
    jsr     game_main
    move.l  old_ssp,-(%sp)          | back to user mode
    move.w  #0x20,-(%sp)
    trap    #1
    addq.l  #6,%sp
    jsr     save_hiscore
    clr.w   -(%sp)                  | Pterm0
    trap    #1

| ---- GEMDOS/XBIOS helpers
    .globl con_print, file_load, file_save, get_rez, phys_base
con_print:                          | (char *s)
    move.l  4(%sp),%a0
    movem.l %d2/%a2,-(%sp)
    move.l  %a0,-(%sp)
    move.w  #9,-(%sp)
    trap    #1
    addq.l  #6,%sp
    movem.l (%sp)+,%d2/%a2
    rts
phys_base:
    movem.l %d2/%a2,-(%sp)
    move.w  #2,-(%sp)
    trap    #14
    addq.l  #2,%sp
    movem.l (%sp)+,%d2/%a2
    move.l  %d0,%a0
    rts
get_rez:
    movem.l %d2/%a2,-(%sp)
    move.w  #4,-(%sp)
    trap    #14
    addq.l  #2,%sp
    movem.l (%sp)+,%d2/%a2
    rts
file_load:                          | (name, buf, long len) -> antal byte eller <0
    movem.l %d2-%d3/%a2-%a4,-(%sp)
    move.l  24(%sp),%a2
    move.l  28(%sp),%a3
    move.l  32(%sp),%a4
    clr.w   -(%sp)
    move.l  %a2,-(%sp)
    move.w  #0x3d,-(%sp)            | Fopen
    trap    #1
    addq.l  #8,%sp
    move.w  #0x3f,%d1               | Fread
    bra.s   file_io
file_save:
    movem.l %d2-%d3/%a2-%a4,-(%sp)
    move.l  24(%sp),%a2
    move.l  28(%sp),%a3
    move.l  32(%sp),%a4
    clr.w   -(%sp)
    move.l  %a2,-(%sp)
    move.w  #0x3c,-(%sp)            | Fcreate
    trap    #1
    addq.l  #8,%sp
    move.w  #0x40,%d1               | Fwrite
file_io:
    tst.l   %d0
    bmi.s   9f
    move.w  %d0,%d3
    move.l  %a3,-(%sp)
    move.l  %a4,-(%sp)
    move.w  %d3,-(%sp)
    move.w  %d1,-(%sp)
    trap    #1
    lea     12(%sp),%sp
    move.l  %d0,%a4
    move.w  %d3,-(%sp)
    move.w  #0x3e,-(%sp)            | Fclose
    trap    #1
    addq.l  #4,%sp
    move.l  %a4,%d0
9:  movem.l (%sp)+,%d2-%d3/%a2-%a4
    rts

| ---- interrupts
    .globl irq_install, irq_remove, vbl_count, raster_ptr
irq_install:
    move.w  #0x2700,%sr
    lea     saved,%a0
    move.l  0x70.w,(%a0)+
    move.l  0x118.w,(%a0)+
    move.l  0x120.w,(%a0)+
    move.b  0xfffffa07.w,(%a0)+
    move.b  0xfffffa09.w,(%a0)+
    move.b  0xfffffa13.w,(%a0)+
    move.b  0xfffffa15.w,(%a0)+
    move.b  0xfffffa17.w,(%a0)+
    move.b  0xfffffa1b.w,(%a0)+
    move.b  0xfffffa21.w,(%a0)+
    move.l  #vbl,0x70.w
    move.l  #acia,0x118.w
    move.l  #timerb,0x120.w
    clr.b   0xfffffa1b.w
    move.b  #0x01,0xfffffa07.w      | only timer B ...
    move.b  #0x40,0xfffffa09.w      | ... and keyboard/joystick
    move.b  #0x01,0xfffffa13.w
    move.b  #0x40,0xfffffa15.w
    move.b  #0x40,0xfffffa17.w      | automatic end-of-interrupt
    move.w  #0x2300,%sr
    rts
irq_remove:
    move.w  #0x2700,%sr
    clr.b   0xfffffa1b.w
    lea     saved,%a0
    move.l  (%a0)+,0x70.w
    move.l  (%a0)+,0x118.w
    move.l  (%a0)+,0x120.w
    move.b  (%a0)+,0xfffffa07.w
    move.b  (%a0)+,0xfffffa09.w
    move.b  (%a0)+,0xfffffa13.w
    move.b  (%a0)+,0xfffffa15.w
    move.b  (%a0)+,0xfffffa17.w
    move.b  1(%a0),0xfffffa21.w
    move.b  (%a0),0xfffffa1b.w
    move.w  #0x2300,%sr
    rts

vbl:
    movem.l %d0-%d7/%a0-%a6,-(%sp)
    clr.b   0xfffffa1b.w
    move.l  raster_ptr,%a0
    move.w  (%a0)+,0xffff8240.w
    move.l  %a0,raster_cur
    move.b  #2,0xfffffa21.w         | new sky colour every other line
    move.b  #8,0xfffffa1b.w
    addq.w  #1,vbl_count
    jsr     vbl_c
    movem.l (%sp)+,%d0-%d7/%a0-%a6
    rte
timerb:
    move.l  %a0,-(%sp)
    move.l  raster_cur,%a0
    move.w  (%a0)+,0xffff8240.w
    move.l  %a0,raster_cur
    move.l  (%sp)+,%a0
    rte
acia:
    movem.l %d0-%d2/%a0-%a2,-(%sp)
1:  btst    #0,0xfffffc00.w
    beq.s   2f
    moveq   #0,%d0
    move.b  0xfffffc02.w,%d0
    move.l  %d0,-(%sp)
    jsr     ikbd_byte
    addq.l  #4,%sp
2:  btst    #0,0xfffffc04.w
    beq.s   3f
    tst.b   0xfffffc06.w
3:  btst    #4,0xfffffa01.w         | more bytes waiting?
    beq.s   1b
    movem.l (%sp)+,%d0-%d2/%a0-%a2
    rte

| ---- void draw_layers(u8 *dst, const u16 *far, const u16 *near)
| 24 lines of mountains only, 24 lines of mountains + forest. Also clears planes 2-3.
    .globl draw_layers
draw_layers:
    movem.l %d2-%d3/%a2,-(%sp)
    move.l  16(%sp),%a1
    move.l  20(%sp),%a0
    move.l  24(%sp),%a2
    moveq   #0,%d0
    moveq   #0,%d1
    moveq   #23,%d2
1:  .rept 20
    move.w  (%a0)+,(%a1)+
    move.w  %d0,(%a1)+
    move.l  %d1,(%a1)+
    .endr
    lea     66(%a0),%a0
    dbra    %d2,1b
    moveq   #23,%d2
2:  .rept 20
    move.w  (%a0)+,(%a1)+
    move.w  (%a2)+,(%a1)+
    move.l  %d1,(%a1)+
    .endr
    lea     66(%a0),%a0
    lea     66(%a2),%a2
    dbra    %d2,2b
    movem.l (%sp)+,%d2-%d3/%a2
    rts

| ---- void blit(const void *src, u8 *dst, long cols, long rows, long srcskip, long dstskip)
    .macro COL
    move.l  (%a0)+,%d0              | mask, duplicated for two planes
    move.l  (%a1),%d1
    and.l   %d0,%d1
    or.l    (%a0)+,%d1
    move.l  %d1,(%a1)+
    and.l   (%a1),%d0
    or.l    (%a0)+,%d0
    move.l  %d0,(%a1)+
    .endm
    .globl blit
blit:
    movem.l %d2-%d5,-(%sp)
    movem.l 20(%sp),%a0-%a1
    movem.l 28(%sp),%d2-%d5         | cols rows srcskip dstskip
    subq.w  #1,%d3
    cmp.w   #2,%d2
    beq.s   blit2
    cmp.w   #3,%d2
    beq.s   blit3
    subq.w  #1,%d2
    move.l  %a2,-(%sp)
    move.w  %d2,%a2
1:  move.w  %a2,%d2
2:  COL
    dbra    %d2,2b
    add.w   %d4,%a0
    add.w   %d5,%a1
    dbra    %d3,1b
    move.l  (%sp)+,%a2
    movem.l (%sp)+,%d2-%d5
    rts
blit2:
    COL
    COL
    add.w   %d4,%a0
    add.w   %d5,%a1
    dbra    %d3,blit2
    movem.l (%sp)+,%d2-%d5
    rts
blit3:
    COL
    COL
    COL
    add.w   %d4,%a0
    add.w   %d5,%a1
    dbra    %d3,blit3
    movem.l (%sp)+,%d2-%d5
    rts

| ---- void wipe(u8 *dst, long cols, long rows)
    .globl wipe
wipe:
    move.l  4(%sp),%a0
    move.l  %d2,-(%sp)
    move.l  %d3,-(%sp)
    move.l  16(%sp),%d0
    move.l  20(%sp),%d1
    moveq   #0,%d2
    subq.w  #1,%d1
    move.w  %d0,%d3
    lsl.w   #3,%d3
    neg.w   %d3
    add.w   #160,%d3
    move.w  %d3,%a1                 | line skip
    subq.w  #1,%d0
1:  move.w  %d0,%d3
2:  move.l  %d2,(%a0)+
    move.l  %d2,(%a0)+
    dbra    %d3,2b
    add.l   %a1,%a0
    dbra    %d1,1b
    move.l  (%sp)+,%d3
    move.l  (%sp)+,%d2
    rts

| ---- 32-bit multiplication for gcc
    .globl __mulsi3
__mulsi3:
    move.w  4(%sp),%d0
    mulu.w  10(%sp),%d0
    move.w  6(%sp),%d1
    mulu.w  8(%sp),%d1
    add.w   %d1,%d0
    swap    %d0
    clr.w   %d0
    move.w  6(%sp),%d1
    mulu.w  10(%sp),%d1
    add.l   %d1,%d0
    rts

    .bss
    .even
old_ssp:    .ds.l 1
raster_ptr: .ds.l 1
raster_cur: .ds.l 1
vbl_count:  .ds.w 1
saved:      .ds.b 24
    .ds.b 6144
stack_top:  .ds.l 2

    .section .note.GNU-stack,"",@progbits
