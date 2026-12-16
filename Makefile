CC := gcc

EFI_INCLUDE_DIR := ./vendor/gnu-efi/inc

GNUEFI_LD_SCRIPT  := ./vendor/gnu-efi/gnuefi/elf_x86_64_efi.lds
GNUEFI_LIB_DIR    := ./vendor/gnu-efi/x86_64/lib
GNUEFI_GNUEFI_DIR := ./vendor/gnu-efi/x86_64/gnuefi
GNUEFI_CRT0       := $(GNUEFI_GNUEFI_DIR)/crt0-efi-x86_64.o
GNUEFI_CFLAGS     := -fpic -ffreestanding -fno-stack-protector -fno-stack-check \
                     -fno-stack-check -fshort-wchar -mno-red-zone -maccumulate-outgoing-args
GNUEFI_LDFLAGS    := -shared -Bsymbolic -L$(GNUEFI_LIB_DIR) -L$(GNUEFI_GNUEFI_DIR) -T$(GNUEFI_LD_SCRIPT)

CFLAGS := -I$(EFI_INCLUDE_DIR) -MMD -MP $(GNUEFI_CFLAGS)
LDFLAGS := --no-undefined $(GNUEFI_LDFLAGS)

SRCS := src/main.c src/paging.c src/file.c src/elf_loader.c src/uefi_environment.c src/cpu_info.c
OBJS := $(patsubst %.c,%.o,$(SRCS))
DEPS := $(patsubst %.c,%.d,$(SRCS))

.PHONY: all
all: gnu-efi build/EFI/BOOT/BOOTX64.EFI

.PHONY: run
run: all
	./qemu.sh

.PHONY:
gnu-efi:
	$(MAKE) -C ./vendor/gnu-efi lib inc gnuefi

build/EFI/BOOT/BOOTX64.EFI: spark.efi
	cp $< $@

spark.efi: spark.so
	objcopy -j .text -j .sdata -j .data -j .rodata -j .dynamic -j .dynsym  -j .rel -j .rela -j .rel.* -j .rela.* -j .reloc --output-target efi-app-x86_64 --subsystem=10 $< $@

spark.so: $(GNUEFI_CRT0) $(OBJS) | build
	$(LD) $(LDFLAGS) -o $@ $^ -lgnuefi -lefi

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

build:
	mkdir -p build/EFI/BOOT

.PHONY: clean
clean:
	rm -rf ./src/*.o
	rm -rf ./src/*.d
	rm -rf ./src/**/.o
	rm -rf ./src/**/.d
	rm -f spark.so
	rm -f spark.efi

.PHONY: deep-clean
deep-clean: clean
	$(MAKE) -C ./vendor/gnu-efi clean
	rm -rf build

-include $(DEPS)
