KDIR ?= /lib/modules/$(shell uname -r)/build
PWD := $(shell pwd)
CC ?= gcc

obj-m += int_stack.o

.PHONY: all module userspace clean

all: module userspace

module:
	$(MAKE) -C $(KDIR) M=$(PWD) modules

userspace: kernel_stack

kernel_stack: kernel_stack.c int_stack.h
	$(CC) -Wall -Wextra -O2 -o $@ kernel_stack.c

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) clean
	rm -f kernel_stack
