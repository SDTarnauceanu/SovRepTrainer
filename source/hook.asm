option casemap:none
.code
PUBLIC CustomsHookBegin
PUBLIC CustomsHookEnd
CustomsHookBegin PROC
    push rbx
    push rsi
    push rdi
    push rbp
    push r12
    push r13
    sub rsp,58h
    mov rbx,rcx
    mov rsi,rdx
    mov rdi,1122334455667788h
    xor eax,eax
    mov ecx,1
    lock cmpxchg dword ptr [rdi+28],ecx
    jne finish
    mov qword ptr [rdi+176],rbx
    ; Calendar-only command, consumed once on the game thread. The game uses
    ; a zero-based day of year and 365-day years (February always has 28 days).
    mov eax,dword ptr [rdi+160D0h]
    cmp eax,dword ptr [rdi+160D4h]
    je date_snapshot
    mov dword ptr [rsp+48h],eax
    mov r8d,dword ptr [rbx+5B8h]
    mov r9d,dword ptr [rbx+5BCh]
    cmp r8d,365
    jae date_invalid
    cmp r9d,1800
    jb date_invalid
    cmp r9d,2999
    ja date_invalid
    mov r10d,dword ptr [rdi+160D8h]
    cmp r10d,1
    je date_decode
    cmp r10d,-1
    jne date_invalid
date_decode:
    lea r11,date_month_lengths
    xor ecx,ecx
date_find_month:
    movzx edx,byte ptr [r11+rcx]
    cmp r8d,edx
    jb date_shift_month
    sub r8d,edx
    inc ecx
    jmp date_find_month
date_shift_month:
    add ecx,r10d
    cmp ecx,12
    jne date_check_previous_year
    xor ecx,ecx
    inc r9d
    jmp date_check_year
date_check_previous_year:
    cmp ecx,-1
    jne date_check_year
    mov ecx,11
    dec r9d
date_check_year:
    cmp r9d,1800
    jb date_invalid
    cmp r9d,2999
    ja date_invalid
    movzx edx,byte ptr [r11+rcx]
    dec edx
    cmp r8d,edx
    cmova r8d,edx
    xor eax,eax
date_sum_months:
    test ecx,ecx
    jz date_apply
    dec ecx
    movzx edx,byte ptr [r11+rcx]
    add eax,edx
    jmp date_sum_months
date_apply:
    add eax,r8d
    mov dword ptr [rbx+5B8h],eax
    mov dword ptr [rbx+5BCh],r9d
    inc dword ptr [rdi+160E8h]
    jmp date_ack
date_invalid:
    inc dword ptr [rdi+160DCh]
date_ack:
    mov eax,dword ptr [rsp+48h]
    mov dword ptr [rdi+160D4h],eax
date_snapshot:
    mov rax,qword ptr [rbx+5B8h]
    mov qword ptr [rdi+160E0h],rax

    ; Only cached sell quotes are scaled. Buy quotes and market coefficients
    ; remain untouched, including the game's sell/buy ordering pass.
    cmp dword ptr [rdi+152],0
    jne price_begin
    cmp dword ptr [rdi+156],0
    je research_begin
price_begin:
    mov eax,dword ptr [rdi+152]
    mov dword ptr [rsp+30h],eax
    mov r12,qword ptr [rbx+0C350h]
    mov r13,qword ptr [rbx+0C358h]
    mov qword ptr [rdi+184],r12
    test r12,r12
    jz price_empty
    cmp r13,r12
    jb price_invalid_vector
    mov rax,r13
    sub rax,r12
    cmp rax,380h*1024
    ja price_invalid_vector
    xor edx,edx
    mov ecx,380h
    div rcx
    test rdx,rdx
    jnz price_invalid_vector
    mov dword ptr [rdi+160],eax
    xor ebp,ebp
price_record:
    cmp r12,r13
    jae price_done
    mov r11,rbp
    shl r11,6
    lea r11,[rdi+r11+60C0h]
    mov rax,qword ptr [r12]
    cmp rax,qword ptr [r11+8]
    jne price_new_name
    mov rax,qword ptr [r12+8]
    cmp rax,qword ptr [r11+16]
    jne price_new_name
    mov rax,qword ptr [r12+16]
    cmp rax,qword ptr [r11+24]
    jne price_new_name
    mov rax,qword ptr [r12+24]
    cmp rax,qword ptr [r11+32]
    je price_same_name
price_new_name:
    movdqu xmm0,xmmword ptr [r12]
    movdqu xmm1,xmmword ptr [r12+16]
    movdqu xmmword ptr [r11+8],xmm0
    movdqu xmmword ptr [r11+24],xmm1
    mov qword ptr [r11+56],0
price_same_name:
    mov qword ptr [r11],r12
    xor ecx,ecx
price_currency:
    mov eax,dword ptr [r12+rcx*4+60h]
    cmp dword ptr [rsp+30h],0
    je price_restore
    cmp dword ptr [r11+rcx*4+56],1
    jne price_capture
    cmp eax,dword ptr [r11+rcx*4+48]
    je price_next_currency
price_capture:
    mov edx,eax
    and edx,7F800000h
    cmp edx,7F800000h
    je price_invalid_quote
    mov dword ptr [r11+rcx*4+40],eax
    movd xmm0,eax
    mov edx,40A00000h
    movd xmm1,edx
    mulss xmm0,xmm1
    movd eax,xmm0
    mov edx,eax
    and edx,7F800000h
    cmp edx,7F800000h
    je price_invalid_quote
    mov dword ptr [r11+rcx*4+48],eax
    mov dword ptr [r11+rcx*4+56],1
    mov dword ptr [r12+rcx*4+60h],eax
    jmp price_next_currency
price_restore:
    cmp dword ptr [r11+rcx*4+56],1
    jne price_next_currency
    cmp eax,dword ptr [r11+rcx*4+48]
    jne price_clear_valid
    mov eax,dword ptr [r11+rcx*4+40]
    mov dword ptr [r12+rcx*4+60h],eax
price_clear_valid:
    mov dword ptr [r11+rcx*4+56],0
    jmp price_next_currency
price_invalid_quote:
    mov dword ptr [rdi+164],1
    mov dword ptr [r11+rcx*4+56],0
price_next_currency:
    inc ecx
    cmp ecx,2
    jb price_currency
    add r12,380h
    inc ebp
    jmp price_record
price_empty:
    mov dword ptr [rdi+160],0
price_done:
    mov eax,dword ptr [rsp+30h]
    mov dword ptr [rdi+156],eax
    jmp research_begin
price_invalid_vector:
    mov dword ptr [rdi+164],1

research_begin:
    mov eax,dword ptr [rdi+112]
    cmp dword ptr [rdi+116],eax
    jae money_begin
    inc dword ptr [rdi+116]
    mov dword ptr [rdi+168],0
    mov r12,qword ptr [rbx+11818h]
    mov r13,qword ptr [rbx+11820h]
    test r12,r12
    jz money_begin
    cmp r13,r12
    jb research_invalid
    mov rax,r13
    sub rax,r12
    cmp rax,138h*1024
    ja research_invalid
    xor edx,edx
    mov ecx,138h
    div rcx
    test rdx,rdx
    jnz research_invalid
research_record:
    cmp r12,r13
    jae research_refresh
    cmp qword ptr [r12+128h],0
    je research_next
    mov eax,dword ptr [r12+120h]
    mov ecx,eax
    and ecx,7F800000h
    cmp ecx,7F800000h
    je research_invalid_progress
    movd xmm0,eax
    mov eax,3F800000h
    movd xmm1,eax
    comiss xmm0,xmm1
    jae research_next
    mov rcx,rbx
    mov rdx,qword ptr [r12+128h]
    mov r8,r12
    call qword ptr [rdi+128]
    mov dword ptr [r12+120h],3F800000h
    mov qword ptr [r12+128h],0
    inc dword ptr [rdi+120]
    inc dword ptr [rdi+168]
    jmp research_next
research_invalid_progress:
    inc dword ptr [rdi+124]
research_next:
    add r12,138h
    jmp research_record
research_refresh:
    cmp dword ptr [rdi+168],0
    je money_begin
    mov rcx,rbx
    call qword ptr [rdi+136]
    mov rcx,qword ptr [rbx+0D450h]
    test rcx,rcx
    jz money_begin
    mov edx,4
    call qword ptr [rdi+144]
    jmp money_begin
research_invalid:
    inc dword ptr [rdi+124]
money_begin:
    ; Currency commands are global: consume each once, never once per customs.
    xor r13d,r13d
check_money:
    ; Public key order is RUB, USD; game memory order is USD, RUB.
    mov r10d,r13d
    xor r10d,1
    mov eax,dword ptr [rdi+r13*4+56]
    cmp dword ptr [rdi+r13*4+64],eax
    jae snapshot_money
    mov rax,qword ptr [rbx+r10*8+5A8h]
    mov rcx,rax
    shr rcx,52
    and ecx,7FFh
    cmp ecx,7FFh
    je invalid_money
    movq xmm0,rax
    addsd xmm0,qword ptr [rdi+88]
    movq rax,xmm0
    mov rcx,rax
    shr rcx,52
    and ecx,7FFh
    cmp ecx,7FFh
    je invalid_money
    mov qword ptr [rbx+r10*8+5A8h],rax
    inc dword ptr [rdi+r13*4+72]
    jmp consumed_money
invalid_money:
    inc dword ptr [rdi+r13*4+80]
consumed_money:
    inc dword ptr [rdi+r13*4+64]
snapshot_money:
    mov rax,qword ptr [rbx+r10*8+5A8h]
    mov qword ptr [rdi+r13*8+96],rax
    inc r13d
    cmp r13d,2
    jb check_money
    mov ecx,dword ptr [rdi+32]
    lea rdx,[rdi+192]
    xor r8d,r8d
find_house:
    cmp r8d,ecx
    jae new_house
    cmp qword ptr [rdx],rsi
    je found_house
    add rdx,24
    inc r8d
    jmp find_house
new_house:
    cmp ecx,1024
    jae unlock_state
    mov qword ptr [rdx],rsi
    mov eax,dword ptr [rdi+16]
    mov dword ptr [rdx+8],eax
    mov eax,dword ptr [rdi+20]
    mov dword ptr [rdx+12],eax
    mov eax,dword ptr [rdi+24]
    mov dword ptr [rdx+16],eax
    inc dword ptr [rdi+32]
    jmp found_house
found_house:
    mov r12,rdx
    xor r13d,r13d
    mov dword ptr [rsp+40h],0
check_type:
    mov eax,dword ptr [rdi+r13*4+16]
    cmp dword ptr [r12+r13*4+8],eax
    jae next_type
    inc dword ptr [r12+r13*4+8]
    mov ebp,500
create_worker:
    ; The game appends each new citizen to customs+BC0's pointer vector.
    mov rax,qword ptr [rsi+0BC8h]
    sub rax,qword ptr [rsi+0BC0h]
    mov qword ptr [rsp+30h],rax
    mov byte ptr [rsp+20h],0
    xor eax,eax
    cmp r13d,2
    setne al
    mov byte ptr [rsp+28h],al
    xor r9d,r9d
    xor r8d,r8d
    mov rdx,rsi
    mov rcx,rbx
    call qword ptr [rdi]
    cmp r13d,1
    je check_education
    cmp dword ptr [rsp+40h],1
    jne count_creation
check_education:
    ; Educate only the single new foreign worker created by this call.
    mov rax,qword ptr [rsi+0BC8h]
    mov rcx,rax
    sub rcx,qword ptr [rsi+0BC0h]
    sub rcx,qword ptr [rsp+30h]
    cmp rcx,8
    jne education_failed
    mov rax,qword ptr [rax-8]
    test rax,rax
    jz education_failed
    cmp dword ptr [rax+748h],0
    je education_failed
    mov edx,3F800000h
    cmp r13d,1
    jne write_education
    mov edx,40000000h
write_education:
    mov dword ptr [rax+0A8h],edx
    jmp count_creation
education_failed:
    inc dword ptr [rdi+52]
count_creation:
    inc dword ptr [rdi+r13*4+36]
    dec ebp
    jnz create_worker
    inc dword ptr [rdi+48]
    cmp dword ptr [rsp+40h],1
    jne next_type
    inc dword ptr [rdi+r13*4+160C4h]
    jmp auto_next_type
next_type:
    inc r13d
    cmp r13d,3
    jb check_type
auto_begin:
    cmp dword ptr [rdi+160C0h],0
    je unlock_state
    mov r8,qword ptr [rsi+0BC0h]
    mov r9,qword ptr [rsi+0BC8h]
    cmp r9,r8
    jb auto_invalid
    mov rax,r9
    sub rax,r8
    cmp rax,800000
    ja auto_invalid
    test eax,7
    jnz auto_invalid
    test r8,r8
    jnz auto_scan_begin
    test r9,r9
    jnz auto_invalid
auto_scan_begin:
    xor r10d,r10d
    xor r11d,r11d
auto_scan:
    cmp r8,r9
    jae auto_counts_ready
    mov rax,qword ptr [r8]
    test rax,rax
    jz auto_scan_next
    cmp dword ptr [rax+748h],0
    je auto_scan_next
    cmp dword ptr [rax+71Ch],0
    jne auto_scan_next
    cmp qword ptr [rax+58h],rsi
    jne auto_scan_next
    mov ecx,dword ptr [rax+0A8h]
    mov edx,ecx
    and edx,7F800000h
    cmp edx,7F800000h
    je auto_scan_next
    movd xmm0,ecx
    mov eax,40000000h
    movd xmm1,eax
    comiss xmm0,xmm1
    jb auto_basic_check
    inc r11d
    jmp auto_scan_next
auto_basic_check:
    mov eax,3F800000h
    movd xmm1,eax
    comiss xmm0,xmm1
    jb auto_scan_next
    inc r10d
auto_scan_next:
    add r8,8
    jmp auto_scan
auto_counts_ready:
    mov dword ptr [rsp+38h],r10d
    mov dword ptr [rsp+3Ch],r11d
    mov dword ptr [rsp+40h],1
    xor r13d,r13d
auto_check_type:
    cmp dword ptr [rdi+160C0h],0
    je unlock_state
    cmp dword ptr [rsp+r13*4+38h],100
    jae auto_next_type
    mov ebp,500
    jmp create_worker
auto_next_type:
    inc r13d
    cmp r13d,2
    jb auto_check_type
    jmp unlock_state
auto_invalid:
    inc dword ptr [rdi+160CCh]
unlock_state:
    mov dword ptr [rdi+28],0
finish:
    mov rcx,rbx
    mov rdx,rsi
    mov rax,qword ptr [rdi+8]
    add rsp,58h
    pop r13
    pop r12
    pop rbp
    pop rdi
    pop rsi
    pop rbx
    jmp rax
date_month_lengths BYTE 31,28,31,30,31,30,31,31,30,31,30,31
CustomsHookBegin ENDP
CustomsHookEnd PROC
    ret
CustomsHookEnd ENDP
END
