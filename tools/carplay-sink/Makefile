CC ?= gcc
CFLAGS ?= -Wall -Wextra -O2 -g
LDLIBS ?= -lusb-1.0 -lpthread

TARGET = carplay-sink
SRC = carplay_sink.c
HDR = carplay_sink.h

.PHONY: all clean static sink

all: sink

sink: $(TARGET)

$(TARGET): $(SRC) $(HDR)
	$(CC) $(CFLAGS) -o $@ $(SRC) $(LDLIBS)

static: $(SRC) $(HDR)
	$(CC) $(CFLAGS) -static -o $(TARGET)-static $(SRC) $(LDLIBS)

clean:
	rm -f $(TARGET) $(TARGET)-static
