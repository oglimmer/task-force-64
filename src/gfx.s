; Three screen modes: text, picture on top (rows 0-9) or sea map on top (rows 0-15).
; VIC bank 3:  $C000 picture colours, $C400 screen, $C800 sprites,
;              $D000 map letters, $D800 text letters (RAM under I/O),
;              $E000 picture / loaded map file (RAM under KERNAL)
        .export _gfx_init, _gfx_copy, _gfx_ram, _gfx_mode, _gfx_bg
        .export _rc_src, _rc_dst, _rc_len
        .importzp ptr1, ptr2
        .segment "BSS"
_gfx_mode:  .res 1              ; 0 text, 1 picture, 2 map
_gfx_bg:    .res 1              ; colour of the sea
phase:      .res 1
_rc_src:    .res 2
_rc_dst:    .res 2
_rc_len:    .res 2
        .segment "RODATA"
glyphs: .byte $66,$00,$3C,$06,$3E,$66,$3E,$00   ; a"
        .byte $66,$00,$3C,$66,$66,$66,$3C,$00   ; o"
        .byte $66,$00,$66,$66,$66,$66,$3E,$00   ; u"
        .byte $3C,$66,$66,$6C,$66,$66,$6C,$60   ; ss
        .byte $66,$18,$3C,$66,$7E,$66,$66,$00   ; A"
        .byte $66,$3C,$66,$66,$66,$66,$3C,$00   ; O"
        .byte $66,$00,$66,$66,$66,$66,$3C,$00   ; U"
split:  .byte 129,129,177       ; raster line before the text part, by mode
        .segment "CODE"

.proc _gfx_init
        sei
        lda $01
        pha
        lda #$31                ; letters ROM at $D000
        sta $01
        ldx #0
        ldy #$10
rd:     lda $D000,x             ; read ROM, write RAM below
wr:     sta $D000,x
        inx
        bne rd
        inc rd+2
        inc wr+2
        dey
        bne rd
        ldx #55                 ; German letters, normal and reverse
gl:     lda glyphs,x
        sta $D800+$61*8,x
        eor #$FF
        sta $DC00+$61*8,x
        dex
        bpl gl
        ldx #0                  ; the map uses letters $00-$5A too
ml:     lda $D800,x
        sta $D000,x
        lda $D900,x
        sta $D100,x
        lda $DA00,x
        sta $D200,x
        inx
        bne ml
        pla
        sta $01
        lda $DD00
        and #$FC                ; VIC bank 3
        sta $DD00
        lda #0
        sta _gfx_mode
        sta phase
        sta $D015
        sta $D017
        sta $D01B
        sta $D01C
        sta $D01D
        lda #$7F                ; no timer IRQ, we use the raster
        sta $DC0D
        lda $DC0D
        lda #<irq
        sta $0314
        lda #>irq
        sta $0315
        lda #$1B
        sta $D011
        lda #129
        sta $D012
        lda #1
        sta $D01A
        sta $D019
        cli
        rts
.endproc

.proc irq
        lda $D019
        sta $D019
        lda phase
        bne bottom
        inc phase
        lda #251
        sta $D012
wait:   lda $D012
line:   cmp #130                ; changed below
        bcc wait
        ldy #8                  ; go to the right border
delay:  dey
        bne delay
        lda #$1B
        ldx #$08
        ldy #$16
        sta $D011
        stx $D016
        sty $D018
        lda #0
        sta $D021
        jmp $EA81               ; short exit
bottom: dec phase
        ldx _gfx_mode
        lda split,x
        sta $D012
        sta line+1
        inc line+1
        cpx #1
        beq pic
        bcc done
        lda _gfx_bg
        sta $D021
        lda #$18
        sta $D016
        lda #$14
        sta $D018
        bne done
pic:    lda #$3B
        sta $D011
        lda #$18
        sta $D016
        lda #$08
        sta $D018
done:   jmp $EA31               ; keyboard and clock
.endproc

; colours of the loaded picture: $EC80 -> $C000, $EE10 -> $D800
.proc _gfx_copy
        sei
        lda $01
        pha
        lda #$35                ; RAM instead of KERNAL, I/O stays
        sta $01
        ldx #0
l1:     lda $EC80,x
        sta $C000,x
        lda $EE10,x
        sta $D800,x
        inx
        bne l1
l2:     lda $ED80,x
        sta $C100,x
        lda $EF10,x
        sta $D900,x
        inx
        cpx #144
        bne l2
        pla
        sta $01
        cli
        rts
.endproc

; copy rc_len bytes from rc_src to rc_dst, both in RAM (also under I/O and KERNAL)
.proc _gfx_ram
        lda _rc_src
        sta ptr1
        lda _rc_src+1
        sta ptr1+1
        lda _rc_dst
        sta ptr2
        lda _rc_dst+1
        sta ptr2+1
        sei
        lda $01
        pha
        lda #$34
        sta $01
        ldy #0
        ldx _rc_len+1
        beq rest
page:   lda (ptr1),y
        sta (ptr2),y
        iny
        bne page
        inc ptr1+1
        inc ptr2+1
        dex
        bne page
rest:   cpy _rc_len
        beq done
        lda (ptr1),y
        sta (ptr2),y
        iny
        bne rest
done:   pla
        sta $01
        cli
        rts
.endproc
