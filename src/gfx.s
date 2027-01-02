; Four screen modes: text, picture on top (rows 0-9), sea map on top (rows 0-15),
; or the title page: picture in rows 0-22, colour bars in the letters, and music.
; VIC bank 3:  $C000 picture colours, $C400 screen, $C800 sprites,
;              $D000 map letters, $D800 text letters (RAM under I/O),
;              $E000 picture / loaded map file (RAM under KERNAL)
        .export _gfx_init, _gfx_copy, _gfx_ram, _gfx_mode, _gfx_bg, _gfx_low
        .import _mus_play, _mus_ping
        .export _rc_src, _rc_dst, _rc_len
        .importzp ptr1, ptr2
BARS = 103                      ; raster lines 131-233, rows 10-22
        .segment "BSS"
_gfx_mode:  .res 1              ; 0 text, 1 picture, 2 map, 3 title
_gfx_bg:    .res 1              ; colour of the sea
phase:      .res 1
wave:       .res 1              ; where the light on the letters is
bars:       .res BARS           ; colours of the letters, line by line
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
split:  .byte 128,128,176,128   ; interrupt line, 3 lines before the text part, by mode
; light on the letters, 0 dark - 4 bright. Two bytes per step: even and odd lines
ramp:   .byte 14,14, 14,3, 3,3, 3,1, 1,1, 1,1, 1,1
.macro  shade n, lines          ; lines must be even
        .repeat lines/2
        .byte n*2, n*2+1
        .endrepeat
.endmacro
steel:  shade 3, 10             ; TASK FORCE is in lines 7-46
        shade 4, 6
        shade 3, 6
        shade 2, 10
        shade 1, 8
        shade 0, 12
        shade 4, 8              ; 64 is in lines 52-97
        shade 3, 8
        shade 2, 12
        shade 1, 8
        shade 0, 16
ripple: .byte 0,0,0,0,0,0,0,0,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,0,0,2,2,2,2
        .byte 0,0,0,0,0,0,0,0,0,0,2,2,2,2,2,2,2,2,0,0,0,0,0,0,0,0,0,0,0,0,2,2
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
        lda _gfx_mode
        cmp #3
        bne wait
        ldx #0                  ; title: a new colour for the letters in each line
        ldy #130
bar:    lda bars,x
in:     cpy $D012
        bcs in
        sta $D021
        iny
        inx
        cpx #BARS
        bne bar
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
        inc line+1              ; the switch is 2 lines later: enough time to get here
        inc line+1
        cpx #3
        beq title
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
title:  lda #234                ; the text part starts after row 22
        sta line+1
        lda #$3B
        sta $D011
        lda #$18
        sta $D016
        lda #$08
        sta $D018
        jsr _mus_play
        jsr light
        jmp $EA31
.endproc

; the colours of the letters for the next frame
.proc light
        lda $A2                 ; the ripples go down slowly
        lsr
        bcc :+
        dec wave
:       ldx #BARS-1
l:      txa
        clc
        adc wave
        and #63
        tay
        lda ripple,y
        clc
        adc steel,x
        tay
        lda ramp,y
        sta bars,x
        dex
        bpl l
        lda _mus_ping           ; the sonar hits: a white band runs up
        sec
        sbc #22
        bcc done
        cmp #56
        bcs done
        asl
        sta bars                ; line = BARS - 2 * time (bars itself is not visible)
        lda #BARS
        sec
        sbc bars
        bcc done
        tax
        ldy #7
        lda #1
w:      cpx #BARS
        bcs :+
        sta bars,x
:       inx
        dey
        bne w
done:   rts
.endproc

; colours of the lower part of the title: $FCC0 -> $C190, $FEC8 -> $D990 (two in one byte)
.proc _gfx_low
        sei
        lda $01
        pha
        lda #$35
        sta $01
        ldx #0
a1:     lda $FCC0,x
        sta $C190,x
        lda $FDC0,x
        sta $C290,x
        inx
        bne a1
a2:     lda $FEC0,x
        sta $C390,x
        inx
        cpx #8
        bne a2
        lda #<$FEC8
        sta ptr1
        lda #>$FEC8
        sta ptr1+1
        lda #<$D990
        sta ptr2
        lda #>$D990
        sta ptr2+1
        ldx #4                  ; 4 x 65 bytes = 520 cells
b1:     ldy #0
b2:     sty cell
        lda (ptr1),y
        pha
        tya
        asl
        tay
        pla
        sta (ptr2),y
        iny
        lsr
        lsr
        lsr
        lsr
        sta (ptr2),y
        ldy cell
        iny
        cpy #65
        bne b2
        lda ptr1
        clc
        adc #65
        sta ptr1
        bcc :+
        inc ptr1+1
        clc
:       lda ptr2
        adc #130
        sta ptr2
        bcc :+
        inc ptr2+1
:       dex
        bne b1
        pla
        sta $01
        cli
        rts
        .segment "BSS"
cell:   .res 1
        .segment "CODE"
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
