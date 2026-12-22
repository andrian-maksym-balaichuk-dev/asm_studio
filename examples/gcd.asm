; gcd(1071, 462) by subtraction -> 21
    mov r0, 1071
    mov r1, 462
loop:
    cmp r0, r1
    je done
    jg left
    sub r1, r0
    jmp loop
left:
    sub r0, r1
    jmp loop
done:
    ret
