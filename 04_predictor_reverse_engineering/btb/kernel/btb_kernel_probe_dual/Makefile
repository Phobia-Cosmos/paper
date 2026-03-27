obj-m := paper_btb_kernel_probe_dual.o
paper_btb_kernel_probe_dual-objs := paper_btb_kernel_probe_dual_main.o paper_btb_kernel_probe_dual_asm.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD  := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
