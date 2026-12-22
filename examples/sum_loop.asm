; sum of 0..9 -> 45
    mov r0, 0
    mov r1, 0
loop:
    cmp r0, 10
    jge done
    add r1, r0
    add r0, 1
    jmp loop
done:
    ret r1
