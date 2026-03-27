obj-m := paper_user_kernel_page_bridge.o
ccflags-y += -I$(src)/../../..

KDIR ?= /usr/src/linux-headers-6.6-th1520

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
