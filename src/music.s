; The title music player. _mus_play runs once per frame, from the raster interrupt.
; Pattern:  $00-$5F note, $60 rest, $62 sonar light, $80+n length, $A0+n instrument, $FF end
; Order:    $00-$7F pattern, $80-$BF move by n-$A0 half tones, $C0+n instrument, $FF n go back to n
        .export _mus_init, _mus_play, _mus_ping
        .include "song.s"
pp = $FB                        ; free zero page, not used by cc65 or the KERNAL
        .segment "BSS"
_mus_ping: .res 1               ; frames since the last sonar ping
tick:   .res 1
cut:    .res 1
fr:     .res 2
dur:    .res 3
lens:   .res 3                  ; length of the notes now
ordp:   .res 3
patl:   .res 3
path:   .res 3
move:   .res 3
base:   .res 3                  ; note
ins:    .res 3
wp:     .res 3                  ; place in the sound program
pph:    .res 3                  ; pulse
age:    .res 3
        .segment "RODATA"
sidofs: .byte 0,7,14
vibmul: .byte 0,1,2,1
        .segment "CODE"

.proc _mus_init
        ldx #24
        lda #0
clr:    sta $D400,x
        dex
        bpl clr
        ldx #2
v:      lda o_start,x
        sta ordp,x
        lda #0
        sta ins,x
        sta pph,x
        sta age,x
        lda #$60
        sta base,x
        lda #1
        sta dur,x
        jsr nextpat
        dex
        bpl v
        lda #0
        sta tick
        lda #$30
        sta cut
        lda #255
        sta _mus_ping
        lda #$82                ; filter: voice 2, the bass
        sta $D417
        lda #$1F
        sta $D418
        rts
.endproc

; X = voice: take the next pattern from the order list
.proc nextpat
        ldy ordp,x
get:    lda orders,y
        iny
        cmp #$FF
        beq back
        cmp #$C0
        bcs instr
        cmp #$80
        bcs shift
        sta fr
        tya
        sta ordp,x
        ldy fr
        lda patlo,y
        sta patl,x
        lda pathi,y
        sta path,x
        rts
shift:  sbc #$A0                ; carry is set
        sta move,x
        jmp get
instr:  and #$3F
        sta ins,x
        jmp get
back:   lda orders,y            ; counted from the start of this voice
        clc
        adc o_start,x
        tay
        jmp get
.endproc

.proc _mus_play
        lda _mus_ping
        cmp #255
        beq :+
        inc _mus_ping
:       lda cut                 ; the filter closes slowly after each bass note
        cmp #$34
        bcc :+
        sbc #3
        sta cut
:       sta $D416
        dec tick
        bpl :+
        lda #TEMPO-1
        sta tick
:       ldx #2
voice:  lda tick
        cmp #TEMPO-1
        bne nostep
        dec dur,x
        bne sound
        jsr newnote
        jmp sound
nostep: cmp #1                  ; two frames before the next note: reset the envelope
        bne sound
        lda dur,x
        cmp #1
        bne sound
        lda #$60
        sta base,x
        ldy sidofs,x
        lda #0
        sta $D405,y
        sta $D406,y
        lda #$40
        sta $D404,y
sound:  jsr voicerun
        dex
        bpl voice
        rts
.endproc

.proc newnote
        lda patl,x
        sta pp
        lda path,x
        sta pp+1
        ldy #0
get:    lda (pp),y
        iny
        cmp #$FF
        bne :+
        jsr nextpat
        jmp newnote
:       cmp #$A0
        bcs instr
        cmp #$80
        bcs len
        cmp #$62
        bne play
        lda #0
        sta _mus_ping
        beq get
instr:  sbc #$A0
        sta ins,x
        jmp get
len:    and #$1F
        sta lens,x              ; also for the next notes
        jmp get
play:   sta base,x
        tya                     ; the pattern goes on here
        clc
        adc pp
        sta patl,x
        lda pp+1
        adc #0
        sta path,x
        lda lens,x
        sta dur,x
        lda base,x
        cmp #$60
        beq done
        clc
        adc move,x
        sta base,x
        lda #0
        sta age,x
        ldy ins,x
        lda i_wt,y
        sta wp,x
        lda i_ad,y
        pha
        lda i_sr,y
        ldy sidofs,x
        sta $D406,y
        pla
        sta $D405,y
        cpx #1
        bne done
        lda #$68                ; a new bass note opens the filter
        sta cut
done:   rts
.endproc

; one frame of sound: program, pulse, vibrato
.proc voicerun
        lda base,x
        cmp #$60
        bcc :+
        ldy sidofs,x            ; rest: gate off
        lda #$40
        sta $D404,y
        rts
:       inc age,x
        bne :+
        dec age,x
:       ldy wp,x
        lda wt_wave,y
        bne :+
        lda wt_note,y           ; loop
        tay
        lda wt_wave,y
:       pha
        lda wt_note,y
        bmi fixed
        clc
        adc base,x
fixed:  and #$7F
        sta fr
        iny
        tya
        sta wp,x
        ldy fr
        lda freqlo,y
        sta fr
        lda freqhi,y
        sta fr+1
        ldy ins,x               ; pulse
        lda pph,x
        clc
        adc i_ps,y
        sta pph,x
        bpl :+
        eor #$FF
:       pha
        lsr
        lsr
        lsr
        lsr
        clc
        adc i_pw,y
        sta pp+1
        pla
        asl
        asl
        asl
        asl
        ldy sidofs,x
        sta $D402,y
        lda pp+1
        sta $D403,y
        ldy ins,x
        lda i_vib,y
        beq put
        lda age,x
        cmp #14
        bcc put
        and #3
        tay
        lda vibmul,y
        tay
        beq put
        lda fr+1
        sta pp
vib:    lda age,x
        and #4
        bne down
        lda fr
        clc
        adc pp
        sta fr
        bcc next
        inc fr+1
        bcs next
down:   lda fr
        sec
        sbc pp
        sta fr
        bcs next
        dec fr+1
next:   dey
        bne vib
put:    ldy sidofs,x
        lda fr
        sta $D400,y
        lda fr+1
        sta $D401,y
        pla
        sta $D404,y
        rts
.endproc
