	.option norvc
	.text

	.align 6
	.global victim_stub
	.type victim_stub, @function
victim_stub:
	addi a0, a0, 1
	j victim_target
	.rept 15
	  nop
	.endr
victim_target:
	ret

	.align 6
	.global samepc_stub
	.type samepc_stub, @function
samepc_stub:
	addi a0, a0, 3
	j samepc_target
	.rept 15
	  nop
	.endr
samepc_target:
	ret

	.macro THRASH_BLOCK
	  j L1_\@
	  .rept 15
	    nop
	  .endr
L1_\@:
	  j L2_\@
	  .rept 15
	    nop
	  .endr
L2_\@:
	  nop
	.endm

	.macro NOP_BLOCK
	  .rept 33
	    nop
	  .endr
	.endm

	.align 6
	.global unique_pc_thrash
	.type unique_pc_thrash, @function
unique_pc_thrash:
	.rept 1024
	  THRASH_BLOCK
	.endr
	ret

	.align 6
	.global nop_thrash
	.type nop_thrash, @function
nop_thrash:
	.rept 1024
	  NOP_BLOCK
	.endr
	ret
