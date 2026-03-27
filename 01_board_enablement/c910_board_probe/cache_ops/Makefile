obj-m := cache_ops.o

KDIR ?= /usr/src/linux-headers-6.6-th1520

all:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean

install: all
	sudo insmod cache_ops.ko
	@echo "cache_ops.ko loaded, /dev/cache_ops should be available"

uninstall:
	sudo rmmod cache_ops 2>/dev/null || true
