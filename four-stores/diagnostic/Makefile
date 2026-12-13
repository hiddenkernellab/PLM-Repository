ifndef PS5_PAYLOAD_SDK
$(error Set PS5_PAYLOAD_SDK)
endif
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
all: HiddenKernel-Boot-Test.elf
HiddenKernel-Boot-Test.elf: boot.c
	sed -e "s/ph_text   PT_LOAD FLAGS (0x7)/ph_text   PT_LOAD FLAGS (0x5)/" -e "s/PROVIDE_HIDDEN (__image_start/. = 0x4000; PROVIDE_HIDDEN (__image_start/" $(PS5_PAYLOAD_SDK)/ldscripts/elf_x86_64.x > layout.ld
	$(CC) -O2 -Wall -Wextra -nostartfiles -fPIC -pie -Wl,-T,layout.ld -Wl,-e,main -Wl,-Map=module.map -o $@ boot.c -lkernel
	! grep -E "crt1[.]o|__patch_init|kernel_set_ucred|kernel_copyin" module.map
