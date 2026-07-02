# carplay-shim Makefile
# Cross-compile for ARM (MAYTON Pro2 dongle)
#
# Build on Kali: make
# Clean: make clean

# Cross-compiler (musl 1.1.24 for compatibility)
CC = /opt/musl-old/bin/arm-linux-musleabihf-gcc
STRIP = /opt/musl-old/bin/arm-linux-musleabihf-strip

# Compiler flags
CFLAGS = -Wall -Wextra -O2 -fPIC
LDFLAGS = -shared -ldl -lpthread

# Output
TARGET = libcarplay.so
SRC = src/carplay_shim.c

.PHONY: all clean install

all: $(TARGET)

$(TARGET): $(SRC)
	$(CC) $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)
	$(STRIP) $(TARGET)
	@echo "Built: $(TARGET)"
	@ls -la $(TARGET)

# For local testing (x86_64)
local:
	gcc $(CFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)
	@echo "Built local: $(TARGET)"

clean:
	rm -f $(TARGET)

install: $(TARGET)
	@echo "Copy $(TARGET) to target device /tmp/"
	@echo "Then run: LD_LIBRARY_PATH=/tmp:/mnt/customer/app lylinkapp"
