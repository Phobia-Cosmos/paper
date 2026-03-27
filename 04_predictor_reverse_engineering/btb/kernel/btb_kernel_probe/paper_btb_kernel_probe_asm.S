    .text
    .p2align 6
    .global paper_bkbp_common_target
    .type paper_bkbp_common_target, @function
paper_bkbp_common_target:
    addi a0, a0, 1
    ret

    .p2align 6
    .global paper_bkbp_victim_once
    .type paper_bkbp_victim_once, @function
paper_bkbp_victim_once:
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    .global paper_bkbp_victim_src
paper_bkbp_victim_src:
    j paper_bkbp_common_target

    .p2align 6
    .global paper_bkbp_train_repeat
    .type paper_bkbp_train_repeat, @function
paper_bkbp_train_repeat:
    addi sp, sp, -16
    sd ra, 8(sp)
    beqz a1, 2f
1:
    jal paper_bkbp_victim_once
    addi a1, a1, -1
    bnez a1, 1b
2:
    ld ra, 8(sp)
    addi sp, sp, 16
    ret

    .p2align 6
    .global paper_bkbp_probe_once_timed
    .type paper_bkbp_probe_once_timed, @function
paper_bkbp_probe_once_timed:
    addi sp, sp, -16
    sd ra, 8(sp)
    rdcycle t0
    jal paper_bkbp_victim_once
    rdcycle t1
    sub a0, t1, t0
    ld ra, 8(sp)
    addi sp, sp, 16
    ret
