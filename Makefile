# PHOENIX ZERO — Native C11 Makefile for M5Stack Cardputer Zero (ARM64) & Linux

APP_NAME    := phoenix-zero
VERSION     := 1.0.0

CC_NATIVE   := gcc
CC_ARM64    := aarch64-linux-gnu-gcc

CFLAGS      := -std=c11 -O2 -Wall -Wextra -Wpedantic -Isrc
LDFLAGS     := -lm -lpthread -ldl

CORE_SRCS   := src/gfx.c src/audio.c src/game.c
APP_SRCS    := $(CORE_SRCS) src/platform_cp0.c src/main.c

.PHONY: all cp0 native test deb clean

all: cp0

cp0: build/cp0/$(APP_NAME)

build/cp0/$(APP_NAME): $(APP_SRCS) src/*.h
	@mkdir -p build/cp0
	$(CC_ARM64) $(CFLAGS) -o $@ $(APP_SRCS) $(LDFLAGS)
	aarch64-linux-gnu-strip --strip-unneeded $@

native: build/native/$(APP_NAME)

build/native/$(APP_NAME): $(APP_SRCS) src/*.h
	@mkdir -p build/native
	$(CC_NATIVE) $(CFLAGS) -o $@ $(APP_SRCS) $(LDFLAGS)

test: build/test/test_phoenix
	./build/test/test_phoenix

build/test/test_phoenix: $(CORE_SRCS) src/platform_cp0.c tests/test_phoenix.c src/*.h
	@mkdir -p build/test
	$(CC_NATIVE) $(CFLAGS) -o $@ $(CORE_SRCS) src/platform_cp0.c tests/test_phoenix.c $(LDFLAGS)

deb: cp0
	bash packaging/build-deb.sh $(VERSION)

clean:
	rm -rf build dist
