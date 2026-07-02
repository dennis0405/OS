# 1. QEMU - kernel을 0x80000000L 주소에 로드
# 2. QEMU - kernel의 각 hart도 0x80000000L 주소에 로드
#           (각 hart가 아래 assembly를 모두 별도로 실행)
# 3. CPU(hart) 마다 4KB 스택 설정 
#    4KB 스택 지정 시, 상위 주소에 각 CPU의 sp를 위치
# 4. start.c의 start() 호출
        
        # qemu -kernel loads the kernel at 0x80000000
        # and causes each hart (i.e. CPU) to jump there.
        # kernel.ld causes the following code to
        # be placed at 0x80000000.
.section .text
.global _entry
_entry:
        # set up a stack for C.
        # stack0 is declared in start.c,
        # with a 4096-byte stack per CPU.
        # sp = stack0 + ((hartid + 1) * 4096)
        la sp, stack0
        li a0, 1024*4
        csrr a1, mhartid
        addi a1, a1, 1
        mul a0, a0, a1
        add sp, sp, a0
        # jump to start() in start.c
        call start
spin:
        j spin
