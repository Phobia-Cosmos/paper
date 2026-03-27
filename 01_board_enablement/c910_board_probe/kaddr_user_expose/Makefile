obj-m := kaddr_user_expose.o

KDIR ?= /usr/src/linux-headers-6.6-th1520
CC   ?= gcc

USER_PROBE := user_probe_kaddr

.PHONY: all module user clean load unload

all: module user

module:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

user: $(USER_PROBE)

$(USER_PROBE): user_probe_kaddr.c
	$(CC) -O2 -Wall -Wextra -std=gnu11 -o $@ $<

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f $(USER_PROBE)

load: module
	sudo insmod kaddr_user_expose.ko

unload:
	sudo rmmod kaddr_user_expose 2>/dev/null || true
