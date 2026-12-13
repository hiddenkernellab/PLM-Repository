# Real PS5 payload ELF using ps5-payload-sdk + mbedTLS/curl (no PC ELF).
ifndef PS5_PAYLOAD_SDK
$(error Set PS5_PAYLOAD_SDK to the installed ps5-payload-sdk path)
endif
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

PYTHON := python3
TARGET := $(PS5_PAYLOAD_SDK)/target
CFLAGS := -O2 -Wall -Wextra -Wno-unused-parameter -I$(TARGET)/include -I.
CFLAGS += -ffunction-sections -fdata-sections
LIBS := $(TARGET)/lib/libcurl.a $(TARGET)/lib/libmbedtls.a \
    $(TARGET)/lib/libmbedx509.a $(TARGET)/lib/libmbedcrypto.a \
    -L$(TARGET)/lib -lpthread -lSceNetCtl -lSceUserService \
    -lSceSystemService -lSceHttp2 -lSceSsl -lSceNet -lSceSysmodule

all: HiddenKernel-4Stores.elf

assets_cacert_pem.h: gen_asset.py
	wget -q -O cacert.pem https://curl.se/ca/cacert.pem
	$(PYTHON) gen_asset.py cacert.pem $@ hk_cacert_pem
	rm cacert.pem

HiddenKernel-4Stores.elf: main.c legacy.h manager.h ui.h visuals.h assets_cacert_pem.h
	$(CC) $(CFLAGS) -Wl,--gc-sections -o $@ main.c $(LIBS) -lScePad -lSceVideoOut
	$(PS5_PAYLOAD_SDK)/bin/prospero-strip $@
