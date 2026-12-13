# Development-only userland ELF. No PLM runtime or privileged startup.
ifndef PS5_PAYLOAD_SDK
$(error Set PS5_PAYLOAD_SDK to the installed ps5-payload-sdk path)
endif
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

PYTHON := python3
TARGET := $(PS5_PAYLOAD_SDK)/target
CFLAGS := -O2 -Wall -Wextra -Wno-unused-parameter -I$(TARGET)/include -I. -Izlib
CFLAGS += -ffunction-sections -fdata-sections
LIBS := $(TARGET)/lib/libcurl.a $(TARGET)/lib/libmbedtls.a \
    $(TARGET)/lib/libmbedx509.a $(TARGET)/lib/libmbedcrypto.a \
    -L$(TARGET)/lib -lpthread -lSceNetCtl -lSceUserService \
    -lSceSystemService -lSceHttp2 -lSceSsl -lSceNet -lSceSysmodule -lSceAppInstUtil

all: HiddenKernel-4Stores.elf
ZOBJ := $(addprefix zlib/,adler32.o crc32.o inflate.o inftrees.o inffast.o zutil.o)
zlib/%.o: zlib/%.c
	$(CC) $(CFLAGS) -c $< -o $@

assets_cacert_pem.h: gen_asset.py
	wget -q -O cacert.pem https://curl.se/ca/cacert.pem
	$(PYTHON) gen_asset.py cacert.pem $@ hk_cacert_pem
	rm cacert.pem

launcher_icon.h: launcher-icon.png gen_asset.py
	$(PYTHON) gen_asset.py launcher-icon.png $@ hkl_launcher_icon

HiddenKernel-4Stores.elf: shortcut.h launcher_icon.h main.c $(ZOBJ) manifest.h archive.h legacy.h inventory.h manager.h web_startup.h browser.h browser_page.h latest.h ui.h visuals.h assets_cacert_pem.h
	sed -e "s/ph_text   PT_LOAD FLAGS (0x7)/ph_text   PT_LOAD FLAGS (0x5)/" -e "s/PROVIDE_HIDDEN (__image_start/. = 0x4000; PROVIDE_HIDDEN (__image_start/" $(PS5_PAYLOAD_SDK)/ldscripts/elf_x86_64.x > layout.ld
	$(CC) $(CFLAGS) -nostartfiles -fPIC -pie -Wl,-T,layout.ld -Wl,-e,main -Wl,--gc-sections -Wl,-Map=module.map -o $@ main.c $(ZOBJ) $(LIBS) -lkernel
	! grep -E "crt1[.]o|__patch_init|kernel_set_ucred|kernel_copyin" module.map
	@echo "Development module only"
