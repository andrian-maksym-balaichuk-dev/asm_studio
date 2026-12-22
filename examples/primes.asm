; counts the primes below 50 -> 15
    mov r1, 2          ; candidate
next:
    mov r2, 2          ; divisor
try:
    mov r3, r2
    mul r3, r2
    cmp r3, r1
    jg prime
    mov r4, r1
    div r4, r2
    mul r4, r2
    cmp r4, r1
    je composite
    add r2, 1
    jmp try
prime:
    add r0, 1
composite:
    add r1, 1
    cmp r1, 50
    jl next
    ret
