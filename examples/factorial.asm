; 6! -> 720
    mov r0, 1
    mov r1, 6
loop:
    cmp r1, 1
    jle done
    mul r0, r1
    sub r1, 1
    jmp loop
done:
    ret
