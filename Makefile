# Generatore barre PAL + tono 1 kHz — Raspberry Pi 1 bare metal

CROSS   ?= arm-none-eabi-
CC      := $(CROSS)gcc
OBJCOPY := $(CROSS)objcopy

CFLAGS  := -mcpu=arm1176jzf-s -marm -ffreestanding -fno-builtin \
           -O2 -Wall -Wextra -std=c11
LDFLAGS := -nostdlib -nostartfiles -Wl,-T,linker.ld

SRCS_C := $(wildcard src/*.c)
SRCS_S := $(wildcard src/*.S)
OBJS   := $(SRCS_C:.c=.o) $(SRCS_S:.S=.o)

all: kernel.img

kernel.img: kernel.elf
	$(OBJCOPY) -O binary $< $@

kernel.elf: $(OBJS) linker.ld
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $(OBJS) -lgcc

src/%.o: src/%.c $(wildcard src/*.h)
	$(CC) $(CFLAGS) -c -o $@ $<

src/%.o: src/%.S
	$(CC) $(CFLAGS) -c -o $@ $<

# Anteprima del pattern sull'host: usa lo stesso src/pattern.c del firmware,
# quindi mostra esattamente cio' che uscira' dal Pi.
#   make preview            -> doc/pattern-1080p.png e doc/pattern-576i.png
preview: doc/pattern-1080p.png doc/pattern-576i.png

build/preview: tools/preview.c src/pattern.c src/pattern.h
	@mkdir -p build
	$(HOSTCC) -O2 -Wall -Wextra -o $@ tools/preview.c src/pattern.c

doc/pattern-1080p.png: build/preview
	@mkdir -p doc
	./build/preview 1920 1080 build/hd.ppm
	sips -s format png build/hd.ppm --out $@ >/dev/null

doc/pattern-576i.png: build/preview
	@mkdir -p doc
	./build/preview 720 576 build/sd.ppm
	sips -s format png build/sd.ppm --out $@ >/dev/null

HOSTCC ?= cc

clean:
	rm -f src/*.o kernel.elf kernel.img
	rm -rf build

.PHONY: all clean preview
