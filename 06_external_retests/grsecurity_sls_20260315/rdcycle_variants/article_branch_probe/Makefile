obj-m += article_branch_probe.o
article_branch_probe-objs := article_branch_probe_main.o article_branch_probe_asm.o

KDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
