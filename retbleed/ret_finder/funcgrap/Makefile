# SPDX-License-Identifier: GPL-3.0-only
CFLAGS += -O3
CFLAGS += -Wall
CFLAGS += -Wextra
CFLAGS += -Wpedantic
CC=clang

all: funcgrap

funcgrap: ./funcgrap.c
	$(CC) $(CFLAGS) -o $@ ./funcgrap.c
# 	TODO:setcap的作用是什麼?
# A: setcap CAP_SETUID=ep 的作用是给 funcgrap 二进制授予“把自己 euid 切到 root”的能力，这样普通用户也能在程序内部调用 setuid(0) 来启动需要 root 的 tracer。
	sudo setcap CAP_SETUID=ep $@

