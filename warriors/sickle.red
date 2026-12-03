;redcode-94
;name Sickle
;author 42mars sample
;strategy Scanner against papers: compares two cells 4000 apart on a grid of
;strategy 20, in an order spread over the core by a step of 3260. Where they
;strategy differ it lays SPL 0 on 13 cells at each, which stalls the processes of
;strategy a paper that run into them. After one lap it fills the core with SPL 0,
;strategy then clears it with DAT again and again, stopping short of itself.
;assert CORESIZE == 8000
step    equ     3260
width   equ     13
lap     equ     199
len     equ     29

; The grid is ptr+5 plus multiples of 20. Its only point inside the code is
; ptr+5 itself, which the scan reaches at the 400th step; a lap is 199.
        org     scan
inc     dat     #step,  #step
scan    add.f   inc,    ptr
ptr     seq.i   5,      4005
        jmp     found
count   djn.b   scan,   #lap
        jmp     clear
found   mov.ab  #width, left
lay     mov.i   stun,   }ptr
        mov.i   stun,   >ptr
        djn.b   lay,    left
        sub.f   back,   ptr
        jmp     count
clear   mov.i   stun,   >gate
        djn.b   clear,  #CORESIZE-len
        mov.ab  #1,     gate
kill    mov.i   bomb,   >gate
        djn.b   kill,   cells
        mov.ab  #CORESIZE-len, cells
        mov.ab  #1,     gate
        jmp     kill
cells   dat     #0,     #CORESIZE-len
left    dat     #0,     #0
back    dat     #width, #width
stun    spl     #0,     0
bomb    dat     0,      0
gate    dat     0,      1
        end
