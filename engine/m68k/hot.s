| hot.s: position-independent fast routines (GNU as syntax).
| Entry table (bra.w = 4 bytes each); C calls hot_code + 4*k.  Hot variables live at $FFF000.. (abs.w reachable).
	.equ	HINTPTR, 0xFFFFF000	| u32: pointer to next gradient entry (abs.w sign-extended = $FFF000)
	.equ	VDPD, 0xC00000
	.equ	VDPC, 0xC00004

	.section .rodata.hot_code,"a"
	.balign 2
	.globl hot_code
hot_code:
	bra.w	h_hint	| 0
	bra.w	h_copy_l	| 1  (src, nlongs)       -> data port
	bra.w	h_col_tiles	| 2  (ids, tiletab, n)   -> data port
	bra.w	h_col_nt	| 3  (ids, n, firsttile) -> data port
	bra.w	h_fill_w	| 4  (value, n)          -> data port
	bra.w	h_fill_l	| 5  (value, n)          -> data port
	bra.w	h_emit	| 6  (out, src, ns, n, ey, ex, tb) -> d0 = n after emitting ns sprite entries
	bra.w	h_shadow	| 7  (list, q, n) -> d0 = n after the shadow sprites (list entries: cx, gy, variant, pad)
	bra.w	h_sort	| 8  (player y) -> fills ORD ($FF00E0, 9 words): draw order, largest y first (insertion sort, ties keep slot order)
	bra.w	h_bul	| 9  (cam, n) -> d0 = n after player + enemy bullet sprites; appends their shadows to the list at $FF0800 (count $FF07F8)
	bra.w	h_enemy	| 10 (e, cam, n, fh, spr, ec, i) -> d0 = n after this enemy's sprites; also queues the tile upload and pushes its shadow
	bra.w	h_ebul	| 11 (ph, cam, x, y, ph_) enemy bullets: move, life, bounds, hit test against the player
	bra.w	h_pbul	| 12 (start, cam, tp) player bullets: move + hit test; returns (bullet<<8)|(slot+1) at the first hit, else 0
	bra.w	h_emove	| 13 enemies: position += velocity for every active slot
	bra.w	h_shbg	| 14 (list, q, road, expand, navy4) shadows into plane B: mask, flags, dirty tiles, nametable buffer
	bra.w	h_shup	| 15 V-int: upload the dirty shadow tiles and plane B rows 18-21
	bra.w	h_fxput	| 16 (n, f, ex, ly, fx_fh, fx_spr) borrowed-buffer sprite frame (effects, objects, pickups): d0 = n, or $10000|n when a part is not in a buffer yet
	bra.w	h_pkdraw	| 17 (n, start, fxcx, fxcb, fx_fh, fx_spr) pickups: d0 = n, or ((slot+1)<<16)|n when slot's frame needs a buffer
	bra.w	h_lcopy	| 18 (dst, src, nlongs) RAM copy
	bra.w	h_txpix	| 19 (htb, src, x0, w, px, py, rows) HUD text pixels: bits of src rows (7 bytes a row, bit 7 = column 0) columns x0..x0+w-1 -> panel pixel px.. , line py.. (100-115) of the 16 text tiles; colour 5 for 1, 1 for 0
	bra.w	h_fxdraw	| 20 (n, start, fxcx, fx_fh, fx_spr) effects: d0 = n, or ((slot+1)<<16)|n when slot's frame needs a buffer

| H-int: writes colours 13 and 14 of palette line 3 (CRAM $7A) from the per-line table.
| Unused: the H-int is switched off and the gradient is stripe tiles on plane B. Kept so entry numbers stay put.
h_hint:
	move.w	#0x2600,sr	| mask V-int while we own the VDP command/data pair
	movem.l	d0/a0,-(sp)
	move.w	(0xC00008).l,d0	| V counter (high byte): the colour is chosen by line, so lost or late H-ints cannot shift the gradient
	lsr.w	#8,d0
	cmpi.w	#223,d0
	blo.s	.Lh_hint_ok
	move.w	#222,d0
.Lh_hint_ok:	addq.w	#1,d0	| H-int at the end of line L sets the colours for line L+1
	lsl.w	#2,d0
	movea.l	(HINTPTR).w,a0	| gradient table base
	move.l	#0xC07A0000,(VDPC).l
	move.l	(a0,d0.w),(VDPD).l
	movem.l	(sp)+,d0/a0
	rte

h_copy_l:
	move.l	4(sp),a0
	move.l	8(sp),d1
	subq.l	#1,d1
	bmi.s	.Lh_copy_l_done
	lea	(VDPD).l,a1
.Lh_copy_l_l:	move.l	(a0)+,(a1)
	dbra	d1,.Lh_copy_l_l
.Lh_copy_l_done:	rts

h_fill_w:
	move.l	4(sp),d0
	move.l	8(sp),d1
	subq.l	#1,d1
	bmi.s	.Lh_fill_w_done
	lea	(VDPD).l,a1
.Lh_fill_w_l:	move.w	d0,(a1)
	dbra	d1,.Lh_fill_w_l
.Lh_fill_w_done:	rts

h_fill_l:
	move.l	4(sp),d0
	move.l	8(sp),d1
	subq.l	#1,d1
	bmi.s	.Lh_fill_l_done
	lea	(VDPD).l,a1
.Lh_fill_l_l:	move.l	d0,(a1)
	dbra	d1,.Lh_fill_l_l
.Lh_fill_l_done:	rts

| h_col_tiles(ids, tiletab, n): for each id (bit 15 = palette flag, masked), copy the 32-byte tile to the VDP data port
h_col_tiles:
	movem.l	a2-a3,-(sp)
	move.l	12(sp),a0
	move.l	16(sp),a2
	move.l	20(sp),d1
	subq.l	#1,d1
	lea	(VDPD).l,a1
.Lh_col_tiles_row:	moveq	#0,d0
	move.w	(a0)+,d0
	andi.w	#0x7FFF,d0
	lsl.l	#5,d0
	lea	(a2,d0.l),a3
	move.l	(a3)+,(a1)
	move.l	(a3)+,(a1)
	move.l	(a3)+,(a1)
	move.l	(a3)+,(a1)
	move.l	(a3)+,(a1)
	move.l	(a3)+,(a1)
	move.l	(a3)+,(a1)
	move.l	(a3)+,(a1)
	dbra	d1,.Lh_col_tiles_row
	movem.l	(sp)+,a2-a3
	rts

| h_col_nt(ids, n, firsttile): n nametable words: tile = firsttile+i, palette line 3 when the id's bit 15 is set
h_col_nt:
	movem.l	d2-d3,-(sp)
	move.l	12(sp),a0
	move.l	16(sp),d1
	move.l	20(sp),d2
	subq.l	#1,d1
	lea	(VDPD).l,a1
.Lh_col_nt_l:	move.w	(a0)+,d0
	andi.w	#0x8000,d0
	move.w	d0,d3
	lsr.w	#1,d0
	lsr.w	#2,d3
	or.w	d3,d0
	or.w	d2,d0
	move.w	d0,(a1)
	addq.w	#1,d2
	dbra	d1,.Lh_col_nt_l
	movem.l	(sp)+,d2-d3
	rts

| h_emit: copy ns sprite-table entries (dy,dx,size,tileoff words at src) to out as VDP sprite entries.
| word0 = ey+dy, word1 = size<<8 | link (n+1 per entry), word2 = $2000 | (tb+tileoff), word3 = ex+dx.  ey/ex already include +128.
h_emit:
	movem.l	d2-d6,-(sp)
	move.l	24(sp),a0	| out
	move.l	28(sp),a1	| src
	move.l	32(sp),d1	| ns
	move.l	36(sp),d0	| n
	move.l	40(sp),d2	| ey
	move.l	44(sp),d3	| ex
	move.l	48(sp),d4	| tb
	subq.w	#1,d1
	bmi.s	.Lh_emit_done
.Lh_emit_l:	addq.w	#1,d0
	move.w	(a1)+,d5
	add.w	d2,d5
	move.w	d5,(a0)+
	move.w	(a1)+,d6
	add.w	d3,d6
	move.w	(a1)+,d5
	lsl.w	#8,d5
	or.w	d0,d5
	move.w	d5,(a0)+
	move.w	(a1)+,d5
	add.w	d4,d5
	ori.w	#0x2000,d5
	move.w	d5,(a0)+
	move.w	d6,(a0)+
	dbra	d1,.Lh_emit_l
.Lh_emit_done:	movem.l	(sp)+,d2-d6
	rts

| h_shadow: build ground-shadow sprites at SPRBUF ($FF0500) + 8n from q list entries (cx, gy, variant, pad words).
| Variant table (per variant, 5 words): half width, width, first tile, size1 (nt-1)<<2, size2 (-1 = no 2nd sprite; its tile = first+4, x = left+32)
h_shadow:
	movem.l	d2-d6/a2-a3,-(sp)
	move.l	32(sp),a0	| list
	move.l	36(sp),d1	| q
	move.l	40(sp),d0	| n
	lea	(0xFF0500).l,a1
	move.w	d0,d2
	lsl.w	#3,d2
	adda.w	d2,a1
	lea	h_shtab(pc),a2
	subq.w	#1,d1
	bmi.s	.Lh_shadow_done
.Lh_shadow_l:	cmpi.w	#76,d0
	bhi.s	.Lh_shadow_done
	move.w	(a0)+,d2	| centre x
	move.w	(a0)+,d3	| ground y
	move.w	(a0)+,d4	| variant
	addq.l	#2,a0
	move.w	d4,d5
	add.w	d5,d5
	move.w	d4,d6
	lsl.w	#3,d6
	add.w	d6,d5	| variant * 10
	lea	(a2,d5.w),a3
	sub.w	(a3)+,d2	| left = centre - half width
	cmpi.w	#256,d2
	bge.s	.Lh_shadow_next
	move.w	(a3)+,d5	| width
	add.w	d2,d5
	ble.s	.Lh_shadow_next
	move.w	(a3)+,d5	| first tile
	addq.w	#1,d0
	move.w	d3,d6
	addi.w	#139,d6	| line = 12 + gy - 1 (+128): art rows 0-1
	move.w	d6,(a1)+
	move.w	(a3)+,d6	| size
	lsl.w	#8,d6
	or.w	d0,d6
	move.w	d6,(a1)+
	move.w	d5,d6
	ori.w	#0x2000,d6
	move.w	d6,(a1)+
	move.w	d2,d6
	addi.w	#128,d6
	move.w	d6,(a1)+
	move.w	(a3)+,d6	| second sprite size or -1
	bmi.s	.Lh_shadow_next
	addq.w	#1,d0
	move.w	d3,d4
	addi.w	#139,d4
	move.w	d4,(a1)+
	lsl.w	#8,d6
	or.w	d0,d6
	move.w	d6,(a1)+
	addq.w	#4,d5
	ori.w	#0x2000,d5
	move.w	d5,(a1)+
	addi.w	#160,d2
	move.w	d2,(a1)+
.Lh_shadow_next:	dbra	d1,.Lh_shadow_l
.Lh_shadow_done:	andi.l	#0xFFFF,d0
	movem.l	(sp)+,d2-d6/a2-a3
	rts
h_shtab:
	.word	8,16,0xB6,4,-1
	.word	16,32,0xB8,12,-1
	.word	19,38,0xBC,12,0
	.word	21,42,0xC1,12,4

h_sort:
	movem.l	d2-d5/a2-a3,-(sp)
	move.w	30(sp),d2	| player y (low word of the long argument)
	lea	-20(sp),sp
	move.w	d2,(sp)	| ys[0]
	lea	(0xFF00E0).l,a0
	move.w	#8,(a0)	| ord[0] = player
	moveq	#1,d3	| cnt
	lea	(0xFF0200).l,a1	| enemy slot
	moveq	#0,d5	| slot number
.Lh_sort_slot:	moveq	#0,d2
	tst.w	(a1)
	beq.s	.Lh_sort_go
	move.w	12(a1),d2	| y high word
.Lh_sort_go:	move.w	d3,d4	| j = cnt
	lea	(sp),a3
	adda.w	d4,a3
	adda.w	d4,a3	| &ys[j]
	lea	(0xFF00E0).l,a2
	adda.w	d4,a2
	adda.w	d4,a2	| &ord[j]
.Lh_sort_sl:	tst.w	d4
	beq.s	.Lh_sort_ins
	cmp.w	-2(a3),d2
	bls.s	.Lh_sort_ins
	move.w	-2(a3),(a3)
	move.w	-2(a2),(a2)
	subq.l	#2,a3
	subq.l	#2,a2
	subq.w	#1,d4
	bra.s	.Lh_sort_sl
.Lh_sort_ins:	move.w	d2,(a3)
	move.w	d5,(a2)
	addq.w	#1,d3
	lea	64(a1),a1
	addq.w	#1,d5
	cmpi.w	#8,d5
	blo.s	.Lh_sort_slot
	lea	20(sp),sp
	movem.l	(sp)+,d2-d5/a2-a3
	rts

| h_bul: bullet sprites.  Player bullets: 4 x 12 bytes at $FF0080 (x.l, line, dir, act, ground y); enemy bullets: 8 x 16 bytes at $FF0400
| (x.l, height, dir, act, ground y, type, life).  Sprite: 16x8 (size $04), flipped when moving left, x -16 when moving right.
h_bul:
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	36(sp),d7	| camera (long)
	move.l	40(sp),d0	| n
	lea	(0xFF0500).l,a1
	move.w	d0,d2
	lsl.w	#3,d2
	adda.w	d2,a1
	move.w	(0xFF07F8).l,d6	| shadow count
	lea	(0xFF0800).l,a3
	move.w	d6,d2
	lsl.w	#3,d2
	adda.w	d2,a3
	moveq	#0,d5	| pass 0 = player bullets
	lea	(0xFF00D0).l,a2	| BDX: drawn - logic x per player bullet (px)
	lea	(0xFF0080).l,a0
	moveq	#3,d1
	move.w	#0x40C,d4
.Lh_bul_bl:	tst.w	8(a0)
	beq	.Lh_bul_bnext
	move.l	(a0),d2
	sub.l	d7,d2
	asr.l	#8,d2
	asr.l	#7,d2	| sx = (x - cam) >> 15
	cmpi.w	#-48,d2	| off screen (shots now live until 96 bytes left / 192 right): no sprite, no shadow
	blt	.Lh_bul_bnext
	cmpi.w	#304,d2
	bgt	.Lh_bul_bnext
	move.w	#0x2000,d3
	or.w	d4,d3	| tile word
	move.w	d2,d4	| shadow: 16 px from the logic x ($5BCD); (tile base is restored below)
	addq.w	#8,d4
	tst.w	d5
	bne.s	.Lh_bul_epos
	add.w	(a2),d2	| player bullet: drawn position kept (BDX)
.Lh_bul_epos:	tst.w	6(a0)
	ble.s	.Lh_bul_left
	tst.w	d5
	bne.s	.Lh_bul_lok
	subi.w	#16,d2
	bra.s	.Lh_bul_lok
.Lh_bul_left:	ori.w	#0x0800,d3
.Lh_bul_lok:	cmpi.w	#40,d6
	bhs.s	.Lh_bul_nosh
	move.w	d4,(a3)+	| shadow centre x
	move.w	10(a0),(a3)+	| ground y
	clr.w	(a3)+	| variant 0
	addq.l	#2,a3
	addq.w	#1,d6
.Lh_bul_nosh:	addq.w	#1,d0
	move.w	4(a0),d4	| line (player) / height (enemy)
	tst.w	d5
	bne.s	.Lh_bul_eh
	addi.w	#140,d4
	bra.s	.Lh_bul_wr
.Lh_bul_eh:	neg.w	d4
	add.w	10(a0),d4
	addi.w	#140,d4
.Lh_bul_wr:	move.w	d4,(a1)+
	move.w	d0,d4
	ori.w	#0x0400,d4
	move.w	d4,(a1)+
	move.w	d3,(a1)+
	addi.w	#128,d2
	move.w	d2,(a1)+
	move.w	#0x40C,d4	| restore tile base for the pass
	tst.w	d5
	beq.s	.Lh_bul_bnext
	move.w	#0x40E,d4
.Lh_bul_bnext:	tst.w	d5
	beq.s	.Lh_bul_stp
	lea	16(a0),a0
	bra.s	.Lh_bul_bd
.Lh_bul_stp:	lea	12(a0),a0
	addq.l	#2,a2
.Lh_bul_bd:	dbra	d1,.Lh_bul_bl
	tst.w	d5
	bne.s	.Lh_bul_bend
	moveq	#1,d5	| pass 1 = enemy bullets
	lea	(0xFF0400).l,a0
	moveq	#7,d1
	move.w	#0x40E,d4
	bra	.Lh_bul_bl
.Lh_bul_bend:	move.w	d6,(0xFF07F8).l
	andi.l	#0xFFFF,d0
	movem.l	(sp)+,d2-d7/a2-a3
	rts

| h_enemy: sprites for one enemy (see add_enemy_sprites in game.c).  fh rows (8 words): [0]=dr [2]=ns [3]=sprite table index [4]=tiles [5]=y adjust [6]=x adjust
| The enemy's tile buffer is refilled by DMA in the V-int when its frame changes: at most 2 uploads and 56 tiles per frame
| ($FF00B0 count, $FF00BA tiles), so the DMA stays inside the vertical blank.  An enemy whose upload has to wait is drawn
| with the frame its buffer still holds (one frame of animation late) instead of not at all.
h_enemy:
	movem.l	d2-d7/a2-a4,-(sp)
	movea.l	40(sp),a0	| e
	move.l	44(sp),d7	| cam
	move.l	48(sp),d0	| n
	move.w	2(a0),d1	| tindex
	move.w	d1,d2
	lsl.w	#3,d2
	lsl.w	#5,d1
	add.w	d2,d1
	add.w	24(a0),d1	| fid = tindex*40 + frame
	move.l	8(a0),d3
	sub.l	d7,d3
	asr.l	#8,d3
	asr.l	#7,d3	| x on screen (before the frame's x adjust)
	movea.l	52(sp),a1
	move.w	d1,d2
	lsl.w	#4,d2
	adda.w	d2,a1	| fh row of the wanted frame
	move.w	d3,d2
	add.w	12(a1),d2
	cmpi.w	#-90,d2
	blt	.Lh_enemy_ret
	cmpi.w	#256,d2
	bgt	.Lh_enemy_ret
	cmp.w	44(a0),d1	| tiles already in the buffer?
	beq.s	.Lh_enemy_have
	move.w	(0xFF00B0).l,d4
	cmpi.w	#2,d4
	bhs.s	.Lh_enemy_old
	move.w	8(a1),d5
	add.w	(0xFF00BA).l,d5
	cmpi.w	#56,d5
	bhi.s	.Lh_enemy_old
	move.w	d5,(0xFF00BA).l
	move.w	d4,d5
	lsl.w	#2,d5
	lea	(0xFF00B2).l,a3
	adda.w	d5,a3
	move.w	64+2(sp),(a3)+	| slot
	move.w	d1,(a3)
	addq.w	#1,d4
	move.w	d4,(0xFF00B0).l
	move.w	d1,44(a0)
	bra.s	.Lh_enemy_have
.Lh_enemy_old:	move.w	44(a0),d1	| draw what the buffer holds
	cmpi.w	#0xFFFF,d1
	beq	.Lh_enemy_ret
	movea.l	52(sp),a1
	move.w	d1,d2
	lsl.w	#4,d2
	adda.w	d2,a1
.Lh_enemy_have:	move.w	d3,d2
	add.w	12(a1),d2	| ex
	move.w	(0xFF07F8).l,d4	| shadow list
	cmpi.w	#40,d4
	bhs.s	.Lh_enemy_nosh
	lea	(0xFF0800).l,a3
	move.w	d4,d5
	lsl.w	#3,d5
	adda.w	d5,a3
	movea.l	60(sp),a2	| shadow centre offsets
	move.b	(a2,d1.w),d3
	ext.w	d3	| 2 * (X - 16) - frame left, X = x + width / 2 ($516A)
	add.w	d2,d3
	move.w	d3,(a3)+	| reference x
	move.w	12(a0),(a3)+	| ground y
	moveq	#0,d3
	move.b	14(a1),d3	| $10 + the frame's shadow kind (type list, the old "xlist")
	move.w	d3,(a3)+
	addq.w	#1,d4
	move.w	d4,(0xFF07F8).l
.Lh_enemy_nosh:	move.l	12(a0),d3
	swap	d3	| y >> 16
	addi.w	#12,d3
	sub.w	(a1),d3
	sub.w	34(a0),d3
	add.w	10(a1),d3	| ey
	move.w	4(a1),d4	| ns
	move.w	d0,d5
	add.w	d4,d5
	cmpi.w	#79,d5
	bls.s	.Lh_enemy_nsok
	move.w	#79,d4
	sub.w	d0,d4
.Lh_enemy_nsok:	move.w	6(a1),d5	| sprite table index
	andi.l	#0xFFFF,d5
	lsl.l	#3,d5
	add.l	56(sp),d5
	movea.l	d5,a2	| src
	lea	(0xFF0500).l,a3
	move.w	d0,d5
	lsl.w	#3,d5
	adda.w	d5,a3	| out
	move.w	64+2(sp),d5	| slot * 52 + $410 = tile base (52 tiles per slot)
	move.w	d5,d6
	lsl.w	#5,d5
	lsl.w	#4,d6
	add.w	d6,d5
	move.w	64+2(sp),d6
	lsl.w	#2,d6
	add.w	d6,d5
	addi.w	#0x410,d5
	addi.w	#128,d3	| ey + 128
	addi.w	#128,d2	| ex + 128
	subq.w	#1,d4
	bmi.s	.Lh_enemy_ret
.Lh_enemy_l:	addq.w	#1,d0
	move.w	(a2)+,d6
	add.w	d3,d6
	move.w	d6,(a3)+
	move.w	(a2)+,d6
	add.w	d2,d6
	move.w	(a2)+,d7
	lsl.w	#8,d7
	or.w	d0,d7
	move.w	d7,(a3)+
	move.w	(a2)+,d7
	add.w	d5,d7
	ori.w	#0x2000,d7
	move.w	d7,(a3)+
	move.w	d6,(a3)+
	dbra	d4,.Lh_enemy_l
.Lh_enemy_ret:	andi.l	#0xFFFF,d0
	movem.l	(sp)+,d2-d7/a2-a4
	rts

| h_emove: for every active enemy slot (64 bytes at $FF0200): x += vx, y += vy (longs at +8/+12 and +16/+20)
h_emove:
	lea	(0xFF0200).l,a0
	moveq	#7,d1
.Lh_emove_l:	tst.w	(a0)
	beq.s	.Lh_emove_n
	move.l	16(a0),d0
	add.l	d0,8(a0)
	move.l	20(a0),d0
	add.l	d0,12(a0)
.Lh_emove_n:	lea	64(a0),a0
	dbra	d1,.Lh_emove_l
	rts

| h_ebul(ph, cam, x, y, ph_): enemy bullets (8 x 16 bytes at $FF0400: x.l, height, dir, act, ground y, type, life)
h_ebul:
	movem.l	d2-d7/a2,-(sp)
	move.w	34(sp),d7	| ph
	move.l	36(sp),d6
	swap	d6	| camera integer part
	move.l	40(sp),d5
	swap	d5
	addq.w	#3,d5	| player x + 7 - hx (4)
	move.l	44(sp),d4
	swap	d4	| player y
	move.w	50(sp),d3
	subq.w	#4,d3	| player height - 4 ($4D0F, carry clear)
	lea	(0xFF0400).l,a0
	moveq	#7,d1
.Lh_ebul_l:	tst.w	8(a0)
	beq	.Lh_ebul_n
	move.l	#93622,d2
	moveq	#5,d0
	tst.w	12(a0)
	bne.s	.Lh_ebul_t1
	move.l	#74898,d2
	moveq	#4,d0
.Lh_ebul_t1:	tst.w	6(a0)
	ble.s	.Lh_ebul_neg
	add.l	d2,(a0)
	bra.s	.Lh_ebul_a
.Lh_ebul_neg:	sub.l	d2,(a0)
.Lh_ebul_a:
.Lh_ebul_nl:	move.w	(a0),d2
	sub.w	d6,d2
	cmpi.w	#-96,d2	| freed 96 bytes left or 192 bytes right of the camera ($5B79); no time limit
	blt.s	.Lh_ebul_kill
	cmpi.w	#191,d2
	bgt.s	.Lh_ebul_kill
	move.w	(a0),d2	| $4D33: d = x + 4 - (px + 7) in [-hw, hw-1]
	sub.w	d5,d2
	add.w	d0,d2
	add.w	d0,d0
	cmp.w	d0,d2
	bhs.s	.Lh_ebul_n
	move.w	10(a0),d2	| e = y - py in [-3, 4]
	sub.w	d4,d2
	addq.w	#3,d2
	cmpi.w	#7,d2
	bhi.s	.Lh_ebul_n
	move.w	4(a0),d2
	addq.w	#4,d2
	cmp.w	d3,d2
	bge.s	.Lh_ebul_n
	clr.w	8(a0)
	move.w	(0xFF006E).l,d2
	subi.w	#80,d2
	bge.s	.Lh_ebul_hp
	moveq	#0,d2
.Lh_ebul_hp:	move.w	d2,(0xFF006E).l
	bra.s	.Lh_ebul_n
.Lh_ebul_kill:	clr.w	8(a0)
.Lh_ebul_n:	lea	16(a0),a0
	dbra	d1,.Lh_ebul_l
	movem.l	(sp)+,d2-d7/a2
	rts

| h_pbul(start, cam, tp): player bullets (4 x 12 bytes at $FF0080: x.l, line, dir, act, ground y), enemies at $FF0200 (64 bytes each).
h_pbul:
	movem.l	d2-d7/a2-a3,-(sp)
	move.l	36(sp),d6	| start bullet
	move.l	40(sp),d7	| camera
	movea.l	44(sp),a3	| m3_tp
	lea	(0xFF0080).l,a0
	move.w	d6,d0
	mulu.w	#12,d0
	adda.w	d0,a0
.Lh_pbul_bl:	cmpi.w	#4,d6
	bhs	.Lh_pbul_none
	tst.w	8(a0)
	beq	.Lh_pbul_bn
	move.l	#93622,d2
	tst.w	6(a0)
	ble.s	.Lh_pbul_bneg
	add.l	d2,(a0)
	bra.s	.Lh_pbul_bm
.Lh_pbul_bneg:	sub.l	d2,(a0)
.Lh_pbul_bm:	move.l	(a0),d2
	sub.l	d7,d2
	asr.l	#8,d2
	asr.l	#8,d2	| x - camera in bytes
	cmpi.w	#-96,d2	| freed 96 bytes left or 192 bytes right of the camera ($5B79)
	blt	.Lh_pbul_bk
	cmpi.w	#192,d2
	bge	.Lh_pbul_bk
	move.w	10(a0),d4	| ground y of the bullet
	move.w	(a0),d5	| integer x
	lea	(0xFF0200).l,a1
	moveq	#0,d3	| slot
.Lh_pbul_el:	tst.w	(a1)
	beq	.Lh_pbul_en
	tst.w	42(a1)	| dead: no more hit tests ($1099)
	bne	.Lh_pbul_en
	tst.w	50(a1)	| hidden after a door spawn ($1079 >= 0)
	bpl	.Lh_pbul_en
| $02:5709: |shot y - enemy y| <= 4 (hd); +1 to the shot height when it is exactly 4
	move.w	d4,d2
	sub.w	12(a1),d2
	moveq	#0,d1
	cmpi.w	#4,d2
	bne.s	.Lh_pbul_y1
	moveq	#1,d1
.Lh_pbul_y1:	cmpi.w	#-4,d2
	bne.s	.Lh_pbul_y2
	moveq	#1,d1
.Lh_pbul_y2:	addq.w	#4,d2
	cmpi.w	#8,d2
	bhi	.Lh_pbul_en
| x: d = shot x + 4 (hx) - (enemy x + width/2), hit for d in [-10, 8] (pistol hw 5)
	move.w	2(a1),d2
	lsl.w	#5,d2
	movea.l	a3,a2
	adda.w	d2,a2
	move.w	20(a2),d0
	lsr.w	#1,d0
	neg.w	d0
	add.w	d5,d0
	addq.w	#4,d0
	sub.w	8(a1),d0
	addi.w	#10,d0
	cmpi.w	#18,d0
	bhi	.Lh_pbul_en
	move.w	20(a2),d2
	andi.w	#1,d2	| width & 1 (carry left by the centre's LSR)
| height: $88 = frame height + height above it (E_Z)
	move.w	2(a1),d0
	mulu.w	#40,d0
	add.w	24(a1),d0
	lsl.l	#4,d0
	movea.l	48(sp),a2
	lea	(a2,d0.l),a2	| frame header
	move.w	(a2),d0
	add.w	34(a1),d0	| $88 = frame height + height above it
	tst.w	54(sp)	| rule set: 0 = Genesis, 1 = original IIGS
	bne.s	.Lh_pbul_ht
	btst	#0,15(a2)	| Genesis rules: a low-posture frame (flag in the frame header) counts as $88 = 30
	beq.s	.Lh_pbul_ht
	moveq	#30,d0
.Lh_pbul_ht:	subq.w	#4,d0
	add.w	d2,d0	| T = $88 - 4 + (width & 1)
	move.w	d6,d2
	add.w	d2,d2
	lea	(0xFF00C0).l,a2
	move.w	(a2,d2.w),d2	| shot z
	addq.w	#4,d2
	add.w	d1,d2
	cmp.w	d0,d2
	bge	.Lh_pbul_en	| passes over: hit only if z + 4 (+1) < T
	clr.w	8(a0)	| hit: the bullet is spent; C kills the enemy
	move.w	d6,d0
	lsl.w	#8,d0
	add.w	d3,d0
	addq.w	#1,d0
	andi.l	#0xFFFF,d0
	movem.l	(sp)+,d2-d7/a2-a3
	rts
.Lh_pbul_en:	lea	64(a1),a1
	addq.w	#1,d3
	cmpi.w	#8,d3
	blo	.Lh_pbul_el
	bra	.Lh_pbul_bn
.Lh_pbul_bk:	clr.w	8(a0)
.Lh_pbul_bn:	lea	12(a0),a0
	addq.w	#1,d6
	bra	.Lh_pbul_bl
.Lh_pbul_none:	moveq	#0,d0
	movem.l	(sp)+,d2-d7/a2-a3
	rts

| ---------------- plane B shadow compositor ----------------
| Plane B rows 18-21 = IIGS lines 144-175 (the road), 4 x 32 cells; cell = R*32 + C.  RAM:
| $FF1000 mask, cell-major (8 bytes per cell = its 8 lines, bit 7 = left pixel)   $FF1400 flags (cell has shadow this frame)
| $FF1480 nametable buffer (128 words, kept between frames)   $FF1580 upload count, $FF1582 upload list (cells)
| $FF1700 tiles to upload (32 bytes each)   $FF2800 mask last uploaded per cell (= what VRAM tile $780+cell shows)
| $FF2C00 / $FF2E00 cell lists of this and last frame (they alternate; $FF2F02 says which), $FF2F00 last frame's count
| A cell with a shadow shows VRAM tile $780+cell (uploaded only when its mask changed), otherwise the stripe tile $A0+18+R (GT0).
h_shbg:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0	| shadow list (cx, gy, variant, pad)
	move.l	52(sp),d7	| count
	lea	(0xFF1000).l,a2
	lea	(0xFF1400).l,a3
	lea	(0xFF2C00).l,a4	| this frame's cell list: $FF2C00 or $FF2E00 (alternating, $FF2F02 = which)
	tst.w	(0xFF2F02).l
	beq.s	.Lh_shbg_la
	lea	(0xFF2E00).l,a4
.Lh_shbg_la:	move.l	a4,-(sp)	| remember its start
	subq.w	#1,d7
	bmi	.Lh_shbg_gen
.Lh_shbg_ent:	move.w	(a0)+,d2	| reference x (px): kinds 0-15 = 2 * (X - 16) as in $61E5; bullets = their centre
	move.w	(a0)+,d3	| ground y (IIGS line)
	move.w	(a0)+,d4	| $10 + kind (0-15), or < $10 for a bullet (kind 16)
	addq.l	#2,a0
	subi.w	#0x10,d4
	bpl.s	.Lh_shbg_k
	moveq	#16,d4
.Lh_shbg_k:	mulu.w	#20,d4
	lea	h_shk(pc),a5
	adda.w	d4,a5
	move.w	(a5)+,d5	| rows
	subq.w	#1,d5
.Lh_shbg_row:	move.w	d3,d0
	add.w	(a5)+,d0	| line = y + dy (dy = row - 1)
	move.w	d2,d1
	add.w	(a5)+,d1	| x0
	move.w	d1,d6
	add.w	(a5)+,d6	| x1 = x0 + width
	movem.l	d2-d5,-(sp)
	bsr.w	h_span
	movem.l	(sp)+,d2-d5
	dbra	d5,.Lh_shbg_row
.Lh_shbg_nx:	dbra	d7,.Lh_shbg_ent
.Lh_shbg_gen:	move.l	(sp)+,a0	| start of this frame's list
	move.l	a4,d7
	sub.l	a0,d7
	lsr.w	#1,d7	| cells with a shadow this frame
| 1. cells of last frame's list without a shadow now: back to the stripe tile
	lea	(0xFF1480).l,a1
	lea	(0xFF2E00).l,a5
	tst.w	(0xFF2F02).l
	beq.s	.Lh_shbg_lb
	lea	(0xFF2C00).l,a5
.Lh_shbg_lb:	move.w	(0xFF2F00).l,d4
	subq.w	#1,d4
	bmi.s	.Lh_shbg_s2
.Lh_shbg_o:	move.w	(a5)+,d1
	tst.b	(a3,d1.w)
	bne.s	.Lh_shbg_on
	move.w	d1,d2
	lsr.w	#5,d2
	addi.w	#0x6000+0xA0+18,d2
	add.w	d1,d1
	move.w	d2,(a1,d1.w)
.Lh_shbg_on:	dbra	d4,.Lh_shbg_o
.Lh_shbg_s2:	move.w	d7,(0xFF2F00).l
	eori.w	#1,(0xFF2F02).l
| 2. cells with a shadow: own tile; rebuild and queue it only if its mask differs from the uploaded one
	lea	(0xFF2800).l,a4
	lea	(0xFF1582).l,a5
	lea	(0xFF1700).l,a6
	moveq	#0,d3
	subq.w	#1,d7
	bmi	.Lh_shbg_fin
.Lh_shbg_f:	move.w	(a0)+,d5
	clr.b	(a3,d5.w)
	move.w	d5,d0
	lsl.w	#3,d0
	move.l	(a2,d0.w),d1	| mask lines 0-3
	move.l	4(a2,d0.w),d2	| mask lines 4-7
	clr.l	(a2,d0.w)
	clr.l	4(a2,d0.w)
	cmp.l	(a4,d0.w),d1
	bne.s	.Lh_shbg_ch0
	cmp.l	4(a4,d0.w),d2
	beq	.Lh_shbg_own	| VRAM already holds this cell's tile
.Lh_shbg_ch0:	cmpi.w	#6,d3	| at most 6 tile uploads per frame: the rest waits a frame
	bhs	.Lh_shbg_same	| (nametable and uploaded mask unchanged, so it is retried next frame)
.Lh_shbg_chg:	move.l	d1,(a4,d0.w)
	move.l	d2,4(a4,d0.w)
	move.w	d5,(a5)+
	addq.w	#1,d3
	movem.l	d7/a0/a3,-(sp)
	move.l	68(sp),a0	| stripe rows
	move.l	72(sp),a3	| mask byte -> nibble mask
	move.l	76(sp),d6	| shadow colour in all nibbles
	move.w	d5,d0
	andi.w	#0xE0,d0
	adda.w	d0,a0	| this row's 8 stripe longs
	move.l	(a0)+,(a6)+	| start from the plain stripe tile ...
	move.l	(a0)+,(a6)+
	move.l	(a0)+,(a6)+
	move.l	(a0)+,(a6)+
	move.l	(a0)+,(a6)+
	move.l	(a0)+,(a6)+
	move.l	(a0)+,(a6)+
	move.l	(a0)+,(a6)+
	tst.l	d1	| ... and paint only the lines that have shadow
	beq	.Lh_shbg_hb
	rol.l	#8,d1
	moveq	#0,d0
	move.b	d1,d0
	beq.s	.Lh_shbg_p0
	lsl.w	#2,d0
	move.l	(a3,d0.w),d0	| e = shadow pixels of line 0
	move.l	-32(a0),d7	| stripe pixels
	eor.l	d6,d7	| out = navy ^ ((stripe ^ navy) & ~e)
	not.l	d0
	and.l	d0,d7
	eor.l	d6,d7
	move.l	d7,-32(a6)
.Lh_shbg_p0:
	rol.l	#8,d1
	moveq	#0,d0
	move.b	d1,d0
	beq.s	.Lh_shbg_p1
	lsl.w	#2,d0
	move.l	(a3,d0.w),d0	| e = shadow pixels of line 1
	move.l	-28(a0),d7	| stripe pixels
	eor.l	d6,d7	| out = navy ^ ((stripe ^ navy) & ~e)
	not.l	d0
	and.l	d0,d7
	eor.l	d6,d7
	move.l	d7,-28(a6)
.Lh_shbg_p1:
	rol.l	#8,d1
	moveq	#0,d0
	move.b	d1,d0
	beq.s	.Lh_shbg_p2
	lsl.w	#2,d0
	move.l	(a3,d0.w),d0	| e = shadow pixels of line 2
	move.l	-24(a0),d7	| stripe pixels
	eor.l	d6,d7	| out = navy ^ ((stripe ^ navy) & ~e)
	not.l	d0
	and.l	d0,d7
	eor.l	d6,d7
	move.l	d7,-24(a6)
.Lh_shbg_p2:
	rol.l	#8,d1
	moveq	#0,d0
	move.b	d1,d0
	beq.s	.Lh_shbg_p3
	lsl.w	#2,d0
	move.l	(a3,d0.w),d0	| e = shadow pixels of line 3
	move.l	-20(a0),d7	| stripe pixels
	eor.l	d6,d7	| out = navy ^ ((stripe ^ navy) & ~e)
	not.l	d0
	and.l	d0,d7
	eor.l	d6,d7
	move.l	d7,-20(a6)
.Lh_shbg_p3:
.Lh_shbg_hb:	tst.l	d2
	beq	.Lh_shbg_gd
	rol.l	#8,d2
	moveq	#0,d0
	move.b	d2,d0
	beq.s	.Lh_shbg_p4
	lsl.w	#2,d0
	move.l	(a3,d0.w),d0	| e = shadow pixels of line 4
	move.l	-16(a0),d7	| stripe pixels
	eor.l	d6,d7	| out = navy ^ ((stripe ^ navy) & ~e)
	not.l	d0
	and.l	d0,d7
	eor.l	d6,d7
	move.l	d7,-16(a6)
.Lh_shbg_p4:
	rol.l	#8,d2
	moveq	#0,d0
	move.b	d2,d0
	beq.s	.Lh_shbg_p5
	lsl.w	#2,d0
	move.l	(a3,d0.w),d0	| e = shadow pixels of line 5
	move.l	-12(a0),d7	| stripe pixels
	eor.l	d6,d7	| out = navy ^ ((stripe ^ navy) & ~e)
	not.l	d0
	and.l	d0,d7
	eor.l	d6,d7
	move.l	d7,-12(a6)
.Lh_shbg_p5:
	rol.l	#8,d2
	moveq	#0,d0
	move.b	d2,d0
	beq.s	.Lh_shbg_p6
	lsl.w	#2,d0
	move.l	(a3,d0.w),d0	| e = shadow pixels of line 6
	move.l	-8(a0),d7	| stripe pixels
	eor.l	d6,d7	| out = navy ^ ((stripe ^ navy) & ~e)
	not.l	d0
	and.l	d0,d7
	eor.l	d6,d7
	move.l	d7,-8(a6)
.Lh_shbg_p6:
	rol.l	#8,d2
	moveq	#0,d0
	move.b	d2,d0
	beq.s	.Lh_shbg_p7
	lsl.w	#2,d0
	move.l	(a3,d0.w),d0	| e = shadow pixels of line 7
	move.l	-4(a0),d7	| stripe pixels
	eor.l	d6,d7	| out = navy ^ ((stripe ^ navy) & ~e)
	not.l	d0
	and.l	d0,d7
	eor.l	d6,d7
	move.l	d7,-4(a6)
.Lh_shbg_p7:
.Lh_shbg_gd:	movem.l	(sp)+,d7/a0/a3
.Lh_shbg_own:	move.w	d5,d1
	add.w	d1,d1
	move.w	d5,d2
	addi.w	#0x6000+0x780,d2
	move.w	d2,(a1,d1.w)	| the cell shows its own tile
.Lh_shbg_same:	dbra	d7,.Lh_shbg_f
.Lh_shbg_fin:	move.w	d3,(0xFF1580).l
	movem.l	(sp)+,d2-d7/a2-a6
	rts
| h_shk: the shadow shapes, filled in by the builder page from the player's disk. 17 kinds: the original's 16 and a bullet's 16-pixel line.
| Per kind: number of rows, then (line - ground line, x offset, width) x 3.
h_shk:
	.space	340

h_sbtab:
	.word	8,16,1,0	| bullet: 16 px, one row
	.word	16,32,2,0	| E01
	.word	19,38,2,0	| player
	.word	21,42,2,0	| E00

| h_span: d0 = IIGS line, d1 = x0, d6 = x1 (exclusive), a2 = mask, a3 = flags, a4 = list of marked cells (appended)
| uses d0 d1 d4 d6 a1 a6 (d2/d3 saved); walks the cells with pointers (mask bytes 8 apart, flags 1 apart)
h_span:
	subi.w	#144,d0
	bmi.s	.Lh_span_ret0
	cmpi.w	#32,d0
	bhs.s	.Lh_span_ret0
	tst.w	d1
	bpl.s	.Lh_span_c0
	moveq	#0,d1
.Lh_span_c0:	cmpi.w	#256,d6
	ble.s	.Lh_span_c1
	move.w	#256,d6
.Lh_span_c1:	cmp.w	d6,d1
	blt.s	.Lh_span_go
.Lh_span_ret0:	rts
.Lh_span_go:	movem.l	d2-d3,-(sp)
	move.w	d0,d4
	andi.w	#7,d4
	move.w	d0,d3
	lsr.w	#3,d3
	lsl.w	#5,d3	| R*32 = first cell of the row
	move.w	d3,d2
	lsl.w	#3,d2	| R*256
	add.w	d4,d2
	lea	(a2,d2.w),a1	| mask byte of (row R, this line) for cell 0 of the row
	lea	(a3,d3.w),a6	| flag of cell 0 of the row
	subq.w	#1,d6
	move.w	d1,d0
	lsr.w	#3,d0	| first column
	move.w	d6,d4
	lsr.w	#3,d4
	sub.w	d0,d4	| columns after the first
	andi.w	#7,d1
	andi.w	#7,d6
	move.b	h_lead(pc,d1.w),d1
	move.b	h_tail(pc,d6.w),d6
	move.w	d0,d2
	lsl.w	#3,d2
	adda.w	d2,a1	| -> cell C0 (cells are 8 bytes apart)
	adda.w	d0,a6
	add.w	d3,d0	| d0 = cell number of C0
	tst.w	d4
	bne.s	.Lh_span_first
	and.b	d6,d1	| one cell only
	or.b	d1,(a1)
	tst.b	(a6)
	bne.s	.Lh_span_end
	st	(a6)
	move.w	d0,(a4)+
	bra.s	.Lh_span_end
.Lh_span_first:	or.b	d1,(a1)
	tst.b	(a6)+
	bne.s	.Lh_span_f1
	st	-1(a6)
	move.w	d0,(a4)+
.Lh_span_f1:	addq.w	#8,a1
	addq.w	#1,d0
	subq.w	#2,d4	| full cells between first and last
	bmi.s	.Lh_span_last
.Lh_span_mid:	st	(a1)
	addq.w	#8,a1
	tst.b	(a6)+
	bne.s	.Lh_span_m1
	st	-1(a6)
	move.w	d0,(a4)+
.Lh_span_m1:	addq.w	#1,d0
	dbra	d4,.Lh_span_mid
.Lh_span_last:	or.b	d6,(a1)
	tst.b	(a6)
	bne.s	.Lh_span_end
	st	(a6)
	move.w	d0,(a4)+
.Lh_span_end:	movem.l	(sp)+,d2-d3
	rts
h_lead:	.byte	0xFF,0x7F,0x3F,0x1F,0x0F,0x07,0x03,0x01
h_tail:	.byte	0x80,0xC0,0xE0,0xF0,0xF8,0xFC,0xFE,0xFF

| h_shup (V-int, auto-increment 2): queued tiles to $F000 + 32*cell, then the nametable words of rows 18-21 that changed
| (copy of what VRAM holds at $FF3100)
h_shup:
	movem.l	d2-d3/a2,-(sp)
	lea	(0xFF1582).l,a0
	lea	(0xFF1700).l,a1
	lea	(VDPD).l,a2
	move.w	(0xFF1580).l,d1
	subq.w	#1,d1
	bmi.s	.Lh_shup_nt
.Lh_shup_t:	moveq	#0,d0
	move.w	(a0)+,d0
	addi.w	#0x780,d0
	lsl.l	#5,d0	| VRAM address
	move.l	d0,d2
	andi.l	#0x3FFF,d2
	swap	d2
	ori.l	#0x40000000,d2
	lsr.l	#8,d0
	lsr.l	#6,d0
	or.w	d0,d2
	move.l	d2,(VDPC).l
	move.l	(a1)+,(a2)
	move.l	(a1)+,(a2)
	move.l	(a1)+,(a2)
	move.l	(a1)+,(a2)
	move.l	(a1)+,(a2)
	move.l	(a1)+,(a2)
	move.l	(a1)+,(a2)
	move.l	(a1)+,(a2)
	dbra	d1,.Lh_shup_t
.Lh_shup_nt:	lea	(0xFF1480).l,a1	| nametable buffer
	lea	(0xFF3100).l,a0	| what plane B rows 18-21 hold now
	moveq	#63,d1
	moveq	#0,d3	| long index (2 cells)
.Lh_shup_c:	move.l	(a1)+,d0
	cmp.l	(a0)+,d0
	beq.s	.Lh_shup_n2
	move.l	d0,-4(a0)
	move.w	d3,d2
	andi.w	#15,d2
	lsl.w	#2,d2	| column pair * 4 bytes
	move.w	d3,-(sp)
	lsr.w	#4,d3
	lsl.w	#7,d3	| row * 128
	add.w	d3,d2
	move.w	(sp)+,d3
	addi.w	#0x2900,d2	| $E900 & $3FFF
	swap	d2
	clr.w	d2
	ori.l	#0x40000003,d2
	move.l	d2,(VDPC).l
	move.l	d0,(a2)
.Lh_shup_n2:	addq.w	#1,d3
	dbra	d1,.Lh_shup_c
	movem.l	(sp)+,d2-d3/a2
	rts

| h_fxput(n, f, ex, ly, fx_fh, fx_spr): frame f of the effect / object / pickup set, drawn with its sprite pieces at screen x ex and line ly
| (both +128). Each part of the frame must already be in a buffer (FXB $FF0C40 holds frame*2+part+1, FXBASE $FF0C60 its first tile); the
| buffers used are marked in FXU ($FF0C80). Returns $10000|n when a part is missing (C allocates and uploads it, then calls again).
h_fxput:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),d6	| n
	move.l	44(sp),d5	| f
	move.l	48(sp),d4	| ex
	move.l	52(sp),d3	| ly
	movea.l	56(sp),a2	| fx_fh
	movea.l	60(sp),a3	| fx_spr
	bsr	fxput_r
	bmi.s	.Lh_fxput_miss
	moveq	#0,d0
	move.w	d6,d0
	movem.l	(sp)+,d2-d7/a2-a4
	rts
.Lh_fxput_miss:	moveq	#1,d0
	swap	d0
	move.w	d6,d0
	movem.l	(sp)+,d2-d7/a2-a4
	rts

| h_pkdraw(n, start, fxcx, fxcb, fx_fh, fx_spr): pickups from slot 'start' on ($FF0B00, 16 x 16 bytes; live count $FF0CB4).
| d0 = n when done, or ((slot + 1) << 16) | n when slot's frame is not in a buffer (C puts it there and calls again from that slot).
h_pkdraw:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),d6	| n
	move.l	52(sp),d7	| start slot
	movea.l	64(sp),a5	| fx_fh
	movea.l	68(sp),a6	| fx_spr
	lea	(0xFF0B00).l,a4
	move.w	d7,d0
	lsl.w	#4,d0
	adda.w	d0,a4
.Lh_pkdraw_pl:	cmpi.w	#16,d7
	bhs	.Lh_pkdraw_pdone
	move.w	(a4),d5
	cmpi.w	#0xFFFF,d5
	beq.s	.Lh_pkdraw_pn
	move.w	6(a4),d3	| y
	sub.w	4(a4),d3	| y - z
	bmi.s	.Lh_pkdraw_pn
	move.w	2(a4),d4	| x (bytes)
	move.w	d4,d0
	sub.w	62(sp),d0	| - camera bytes (fxcb low word)
	cmpi.w	#-20,d0
	blt.s	.Lh_pkdraw_pn
	cmpi.w	#128,d0
	bge.s	.Lh_pkdraw_pn
	add.w	d4,d4
	addi.w	#128,d4
	sub.w	58(sp),d4	| ex = 2x + 128 - fxcx
	addi.w	#140,d3	| ly
	addi.w	#64,d5	| frame
	movea.l	a5,a2
	movea.l	a6,a3
	bsr	fxput_r
	bmi.s	.Lh_pkdraw_pmiss
.Lh_pkdraw_pn:	lea	16(a4),a4
	addq.w	#1,d7
	bra.s	.Lh_pkdraw_pl
.Lh_pkdraw_pdone:	moveq	#0,d0
	move.w	d6,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.Lh_pkdraw_pmiss:	move.w	d7,d0
	addq.w	#1,d0
	swap	d0
	move.w	d6,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts

| fxput_r: d6 n, d5 frame, d4 ex, d3 ly, a2 fx_fh, a3 fx_spr -> d6 = n after the pieces; N set (d0 = -1) when a part is not in a buffer.
| Uses d0-d2, d5, d7 (saved), a0, a1, a2, a3.
fxput_r:
	move.l	d7,-(sp)
	move.l	a4,-(sp)
	move.w	d5,d0
	lsl.w	#4,d0
	adda.w	d0,a2	| h
	move.w	d5,d1
	add.w	d1,d1
	addq.w	#1,d1	| tag of part 0
	bsr	.Lfxput_r_find
	bmi	.Lfxput_r_rmiss
	move.w	d0,d7	| tile base of part 0
	movea.w	d0,a4
	cmpi.w	#2,(a2)
	bne.s	.Lfxput_r_one
	addq.w	#1,d1
	bsr	.Lfxput_r_find
	bmi	.Lfxput_r_rmiss
	movea.w	d0,a4	| tile base of part 1
.Lfxput_r_one:	move.w	12(a2),d2	| pieces
	move.w	10(a2),d0	| first piece
	lsl.w	#3,d0
	adda.w	d0,a3
	move.w	d6,d0
	lsl.w	#3,d0
	lea	(0xFF0500).l,a0
	adda.w	d0,a0
	subq.w	#1,d2
	bmi.s	.Lfxput_r_done
.Lfxput_r_pl2:	cmpi.w	#79,d6
	bhs.s	.Lfxput_r_done
	addq.w	#1,d6
	move.w	(a3)+,d0
	add.w	d3,d0
	move.w	d0,(a0)+	| y
	move.w	(a3)+,d1	| dx
	move.w	(a3)+,d0	| size
	lsl.w	#8,d0
	or.w	d6,d0
	move.w	d0,(a0)+	| size | link
	move.w	(a3)+,d0	| part << 8 | tile offset
	move.w	d0,d5
	andi.w	#0xFF,d5
	cmpi.w	#0x100,d0
	bhs.s	.Lfxput_r_p1
	add.w	d7,d5
	bra.s	.Lfxput_r_pt
.Lfxput_r_p1:	move.w	a4,d0
	add.w	d0,d5
.Lfxput_r_pt:	ori.w	#0x2000,d5
	move.w	d5,(a0)+	| tile word (palette line 1)
	add.w	d4,d1
	move.w	d1,(a0)+	| x
	dbra	d2,.Lfxput_r_pl2
.Lfxput_r_done:	movea.l	(sp)+,a4
	move.l	(sp)+,d7
	moveq	#0,d0
	rts
.Lfxput_r_rmiss:	movea.l	(sp)+,a4
	move.l	(sp)+,d7
	moveq	#-1,d0
	rts
.Lfxput_r_find:	lea	(0xFF0C40).l,a1	| FXB: 12 buffers -> d0 = first tile of the buffer holding tag d1, or -1
	moveq	#0,d0
.Lfxput_r_fl:	cmp.w	(a1)+,d1
	beq.s	.Lfxput_r_ff
	addq.w	#1,d0
	cmpi.w	#12,d0
	blo.s	.Lfxput_r_fl
	moveq	#-1,d0
	rts
.Lfxput_r_ff:	lea	(0xFF0C80).l,a1	| FXU: mark used
	move.b	#1,(a1,d0.w)
	add.w	d0,d0
	lea	(0xFF0C60).l,a1	| FXBASE
	move.w	(a1,d0.w),d0
	rts


| h_lcopy(dst, src, nlongs)
h_lcopy:
	movea.l	4(sp),a1
	movea.l	8(sp),a0
	move.l	12(sp),d0
	subq.w	#1,d0
	bmi.s	.Lh_lcopy_x
.Lh_lcopy_l:	move.l	(a0)+,(a1)+
	dbra	d0,.Lh_lcopy_l
.Lh_lcopy_x:	rts

| h_txpix(htb, src, x0, w, px, py, rows): see the table entry. Tile layout: 2 rows x 8 tiles, tile = ((py-100)>>3)*8 + (px>>3).
h_txpix:
	movem.l	d2-d7/a2-a5,-(sp)	| 40 bytes: args at 44(sp)
	movea.l	44(sp),a2	| htb
	movea.l	48(sp),a3	| src (row 0)
	move.l	64(sp),d5
	movea.w	d5,a5	| py
	move.l	68(sp),d6	| rows
	subq.w	#1,d6
	bmi	.Lh_txpix_done
.Lh_txpix_row:	move.w	a5,d0
	subi.w	#100,d0	| by
	move.w	d0,d1
	lsr.w	#3,d1
	lsl.w	#8,d1	| (by >> 3) * 8 tiles * 32 bytes
	andi.w	#7,d0
	add.w	d0,d0
	add.w	d0,d0
	add.w	d0,d1
	movea.w	d1,a4	| row base
	move.l	52(sp),d0
	movea.w	d0,a0	| source column
	move.l	60(sp),d0
	movea.w	d0,a1	| panel column
	move.l	56(sp),d7	| w
	subq.w	#1,d7
	bmi.s	.Lh_txpix_nextr
.Lh_txpix_col:	move.w	a1,d0
	lsr.w	#3,d0
	lsl.w	#5,d0
	move.w	d0,d1
	add.w	a4,d1
	move.w	a1,d0
	andi.w	#7,d0
	lsr.w	#1,d0
	add.w	d0,d1	| byte offset
	move.w	a0,d0
	move.w	d0,d5
	lsr.w	#3,d0
	move.b	(a3,d0.w),d0
	andi.w	#7,d5
	eori.w	#7,d5
	btst	d5,d0
	sne	d0	| d0.b: pixel on
	move.b	(a2,d1.w),d2	| old byte
	move.w	a1,d3
	btst	#0,d3
	bne.s	.Lh_txpix_lo
	andi.b	#0x0F,d2
	tst.b	d0
	beq.s	.Lh_txpix_h0
	ori.b	#0x50,d2
	bra.s	.Lh_txpix_st
.Lh_txpix_h0:	ori.b	#0x10,d2
	bra.s	.Lh_txpix_st
.Lh_txpix_lo:	andi.b	#0xF0,d2
	tst.b	d0
	beq.s	.Lh_txpix_l0
	ori.b	#0x05,d2
	bra.s	.Lh_txpix_st
.Lh_txpix_l0:	ori.b	#0x01,d2
.Lh_txpix_st:	move.b	d2,(a2,d1.w)
	addq.w	#1,a0
	addq.w	#1,a1
	dbra	d7,.Lh_txpix_col
.Lh_txpix_nextr:	lea	7(a3),a3
	addq.w	#1,a5
	dbra	d6,.Lh_txpix_row
.Lh_txpix_done:	movem.l	(sp)+,d2-d7/a2-a5
	rts


| h_fxdraw(n, start, fxcx, fx_fh, fx_spr): effects from slot 'start' on (8 slots of 10 bytes at $FF0780: kind+1, list pos, count,
| frame, x; z/y words at $FF07D0: z << 8 | y). Like h_pkdraw.
h_fxdraw:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),d6	| n
	move.l	52(sp),d7	| start slot
	movea.l	60(sp),a5	| fx_fh
	movea.l	64(sp),a6	| fx_spr
.Lh_fxdraw_l:	cmpi.w	#8,d7
	bhs	.Lh_fxdraw_done
	move.w	d7,d0
	mulu.w	#10,d0
	lea	(0xFF0780).l,a4
	adda.w	d0,a4
	tst.w	(a4)
	beq.s	.Lh_fxdraw_n
	move.w	d7,d0
	add.w	d0,d0
	lea	(0xFF07D0).l,a0
	move.w	(a0,d0.w),d0	| z << 8 | y
	moveq	#0,d3
	move.b	d0,d3	| y
	lsr.w	#8,d0	| z
	sub.w	d0,d3
	addi.w	#140,d3	| ly
	move.w	8(a4),d4	| x (bytes)
	add.w	d4,d4
	addi.w	#128,d4
	sub.w	58(sp),d4	| ex
	move.w	6(a4),d5	| frame
	movea.l	a5,a2
	movea.l	a6,a3
	bsr	fxput_r
	bmi.s	.Lh_fxdraw_miss
.Lh_fxdraw_n:	addq.w	#1,d7
	bra.s	.Lh_fxdraw_l
.Lh_fxdraw_done:	moveq	#0,d0
	move.w	d6,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
.Lh_fxdraw_miss:	move.w	d7,d0
	addq.w	#1,d0
	swap	d0
	move.w	d6,d0
	movem.l	(sp)+,d2-d7/a2-a6
	rts
