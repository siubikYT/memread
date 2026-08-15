KDIR := /lib/modules/$(shell uname -r)/build

obj-m += MemoryReader.o

all:
	$(MAKE) -C $(KDIR) M=$(PWD) LLVM=1 modules

clean:
	$(MAKE) -C $(KDIR) M=$(PWD) LLVM=1 clean

