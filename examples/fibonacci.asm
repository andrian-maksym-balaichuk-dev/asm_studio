; fib(12) by recursion -> 144
    mov r1, 12
    call fib
    ret
fib:
    cmp r1, 2
    jge recurse
    mov r0, r1
    ret
recurse:
    push r1
    sub r1, 1
    call fib
    pop r1
    push r0
    push r1
    sub r1, 2
    call fib
    pop r1
    pop r2
    add r0, r2
    ret
