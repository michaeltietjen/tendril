# Host unit tests for the Zephyr-free logic modules. Each test binary links
# only the pure sources it needs; nothing here may pull in a Zephyr header.
#   make -C tests/host test
CC      ?= cc
CFLAGS  ?= -std=c11 -Wall -Wextra -Werror -g -I../../firmware/src -I.
BUILD   := build
SRC     := ../../firmware/src

SRC_controls  := $(SRC)/controls.c
SRC_music     := $(SRC)/music.c
SRC_voices    := $(SRC)/voices.c
SRC_midiq     := $(SRC)/midiq.c
SRC_glide     := $(SRC)/glide.c $(SRC)/music.c $(SRC)/voices.c
SRC_strum     := $(SRC)/strum.c $(SRC)/music.c $(SRC)/voices.c
SRC_gen       := $(SRC)/gen.c $(SRC)/music.c $(SRC)/voices.c
SRC_fx        := $(SRC)/fx.c $(SRC)/voices.c
SRC_arp       := $(SRC)/arp.c $(SRC)/voices.c
SRC_anim      := $(SRC)/anim.c
SRC_companion := $(SRC)/companion.c $(SRC)/glide.c $(SRC)/strum.c $(SRC)/gen.c \
                 $(SRC)/fx.c $(SRC)/arp.c $(SRC)/music.c $(SRC)/voices.c

TESTS := controls music voices midiq glide strum gen fx arp anim companion

.PHONY: all test clean
all: test

test: $(addprefix $(BUILD)/,$(TESTS))
	@for t in $(TESTS); do echo "== $$t"; $(BUILD)/$$t || exit 1; done

$(BUILD)/%: test_%.c $(wildcard $(SRC)/*.c $(SRC)/*.h) rec.h test_util.h | $(BUILD)
	$(CC) $(CFLAGS) -o $@ $< $(SRC_$*)

$(BUILD):
	mkdir -p $(BUILD)

clean:
	rm -rf $(BUILD)
