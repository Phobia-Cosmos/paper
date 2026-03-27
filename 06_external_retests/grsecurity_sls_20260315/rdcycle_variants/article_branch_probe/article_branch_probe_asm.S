	.text

	.align 6
	.global victim_forward_jump
	.type victim_forward_jump, @function
victim_forward_jump:
	j 1f
	ld t0, 0(a0)
1:
	ret

	.align 6
	.global victim_backward_jump
	.type victim_backward_jump, @function
victim_backward_jump:
	j 2f
1:
	ret
	.align 6
2:
	j 1b
	ld t0, 0(a0)

	.align 6
	.global victim_forward_jalr
	.type victim_forward_jalr, @function
victim_forward_jalr:
	la a1, 1f
	jalr zero, a1, 0
	ld t0, 0(a0)
1:
	ret

	.align 6
	.global victim_backward_jalr
	.type victim_backward_jalr, @function
victim_backward_jalr:
	j 2f
1:
	ret
	.align 6
2:
	la a1, 1b
	jalr zero, a1, 0
	ld t0, 0(a0)

	.align 6
	.global btb_flush_like
	.type btb_flush_like, @function
btb_flush_like:
	.rept 1024
	  j 3f
	  .rept 15
	    .word 0x00000013
	  .endr
3:
	  j 4f
	  .rept 15
	    .word 0x00000013
	  .endr
4:
	  .word 0x00000013
	.endr
	ret
