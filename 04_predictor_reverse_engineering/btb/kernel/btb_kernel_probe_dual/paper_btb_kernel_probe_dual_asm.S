    .option push
    .option norvc
    .text

    .p2align 6
    .global paper_btkd_common_target
    .type paper_btkd_common_target, @function
paper_btkd_common_target:
    addi a0, a0, 1
    ret

    .p2align 12
    .global paper_btkd_victim_a_once
    .type paper_btkd_victim_a_once, @function
paper_btkd_victim_a_once:
    nop
    nop
    nop
    nop
    .global paper_btkd_victim_a_src
paper_btkd_victim_a_src:
    j paper_btkd_common_target
    .rept 11
    nop
    .endr

    .space 4096 - 64

    .global paper_btkd_victim_b_once
    .type paper_btkd_victim_b_once, @function
paper_btkd_victim_b_once:
    nop
    nop
    nop
    nop
    .global paper_btkd_victim_b_src
paper_btkd_victim_b_src:
    j paper_btkd_common_target
    .rept 11
    nop
    .endr

    .p2align 6
    .global paper_btkd_train_a_repeat
    .type paper_btkd_train_a_repeat, @function
paper_btkd_train_a_repeat:
    addi sp, sp, -16
    sd ra, 8(sp)
    beqz a1, 2f
1:
    jal paper_btkd_victim_a_once
    addi a1, a1, -1
    bnez a1, 1b
2:
    ld ra, 8(sp)
    addi sp, sp, 16
    ret

    .p2align 6
    .global paper_btkd_train_b_repeat
    .type paper_btkd_train_b_repeat, @function
paper_btkd_train_b_repeat:
    addi sp, sp, -16
    sd ra, 8(sp)
    beqz a1, 2f
1:
    jal paper_btkd_victim_b_once
    addi a1, a1, -1
    bnez a1, 1b
2:
    ld ra, 8(sp)
    addi sp, sp, 16
    ret

    .p2align 6
    .global paper_btkd_probe_a_once_timed
    .type paper_btkd_probe_a_once_timed, @function
paper_btkd_probe_a_once_timed:
    addi sp, sp, -16
    sd ra, 8(sp)
    rdcycle t0
    jal paper_btkd_victim_a_once
    rdcycle t1
    sub a0, t1, t0
    ld ra, 8(sp)
    addi sp, sp, 16
    ret

    .p2align 6
    .global paper_btkd_probe_b_once_timed
    .type paper_btkd_probe_b_once_timed, @function
paper_btkd_probe_b_once_timed:
    addi sp, sp, -16
    sd ra, 8(sp)
    rdcycle t0
    jal paper_btkd_victim_b_once
    rdcycle t1
    sub a0, t1, t0
    ld ra, 8(sp)
    addi sp, sp, 16
    ret

    .option pop
