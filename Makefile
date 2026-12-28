include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk

synctest.elf: synctest.c
	$(CC) -Wall -O2 -o $@ $<
