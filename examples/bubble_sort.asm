; sorts 5 3 9 1 4 in memory, then returns them as digits -> 13459
    store 0, 5
    store 1, 3
    store 2, 9
    store 3, 1
    store 4, 4
    mov r1, 4          ; pairs left to compare in this pass
pass:
    mov r2, 0          ; address
compare:
    cmp r2, r1
    jge next_pass
    mov r3, r2
    add r3, 1
    load r4, r2
    load r5, r3
    cmp r4, r5
    jle keep
    store r2, r5
    store r3, r4
keep:
    add r2, 1
    jmp compare
next_pass:
    sub r1, 1
    cmp r1, 0
    jg pass
    mov r2, 0
digits:
    load r4, r2
    mul r0, 10
    add r0, r4
    add r2, 1
    cmp r2, 5
    jl digits
    ret
