;redcode-94nop
;name Twin
;author 42mars sample
;strategy Two of our evolved papers in one warrior: Wobbly Djinn III, optimized
;strategy (35 lines, no loop: it spreads early) and Scarlet Heron (10 lines, a
;strategy silk loop: it keeps growing in a long fight against papers). Scarlet
;strategy Heron is first copied 2000 cells away, then both start, Wobbly Djinn
;strategy III first. Both parts are unchanged from warriors/evolved/94nop/.
;assert CORESIZE==8000
        ORG     start
heron
        SPL.B   $1, #0
        SPL.B   $1, $0
        SPL.B   $1, $0
        SPL.B   @0, }2338
        MOV.I   }-1, >-1
        MOV.I   $4, >1773
        MOV.I   $3, }-1808
        MOV.I   $2, }-2700
        JMP.B   $-5, {-5
        DAT.F   >2667, >-2666
djinn
        SPL.B   @0, }-2969
        SPL.AB  $1, $0
        SPL.B   $1, $0
        SPL.B   $1, $0
        SPL.B   @0, }-3851
        MOV.I   }-1, >-1
        SPL.B   @0, }1213
        MOV.I   }-1, >-1
        SPL.BA  @0, }2341
        MOV.I   }-1, >-1
        MOV.I   }-1, >-2222
        MOV.I   }-1, >907
        MOV.I   }-1, >1984
        MOV.I   }-1, >19
        MOV.I   }20, >1
        DAT.I   $1646, }1213
        JMP.B   $673, {16
        JMN.F   {1, *-2884
        JMZ.BA  <0, $-3743
        MUL.A   {14, }6
        MOV.I   }-1, >-1
        MOV.I   }-1, >-2222
        MOV.I   }-1, >3565
        MOV.I   $2, }8
        JMP.B   $-5, $-3
        SPL.B   @0, }2365
        MOV.I   $2, $606
        SLT.B   $-5, {-5
        MOV.I   $2, $1213
        DAT.F   >-3105, >-2657
        MOV.I   }-1, >3536
        MOV.I   }-1, >1307
        DAT.I   $2, }1213
        MOV.I   }-1, >1
        DAT.I   $-3176, }1213
start   MOV.I   {src, <dst          ; copy the heron, last line first
        MOV.I   {src, <dst
        MOV.I   {src, <dst
        MOV.I   {src, <dst
        MOV.I   {src, <dst
        MOV.I   {src, <dst
        MOV.I   {src, <dst
        MOV.I   {src, <dst
        MOV.I   {src, <dst
        MOV.I   {src, <dst
        SPL.B   djinn+1, 0          ; the djinn starts at its line 1
        JMP.B   @dst, 0             ; the copied heron
src     DAT.F   heron+10, 0
dst     DAT.F   0, heron+10+2000
END
