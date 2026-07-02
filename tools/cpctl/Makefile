# cpctl Makefile
# Cross-compile for ARM32 musl, or native build for testing

# Native build by default
CC ?= gcc
CFLAGS = -Wall -Wextra -O2 -DNDEBUG
LDFLAGS = -lpthread

# Civetweb defines
CFLAGS += -DUSE_WEBSOCKET=1 -DNO_SSL=1 -DNO_CGI=1 -DNO_FILES

# Source files
SRC = src/cpctl.c src/lylink_client.c
OBJ = $(SRC:.c=.o)
TARGET = cpctl

# Cross-compilation for ARM32 musl
# Requires: musl-cross toolchain (arm-linux-musleabihf)
CROSS_CC = arm-linux-musleabihf-gcc
CROSS_CFLAGS = $(CFLAGS) -static
CROSS_LDFLAGS = -static -lpthread

.PHONY: all clean native cross deploy test package package-native

all: native

native: $(TARGET)

$(TARGET): $(SRC) src/civetweb.c src/civetweb.h src/lylink_protocol.h src/lylink_client.h
	$(CC) $(CFLAGS) -I src -o $@ src/cpctl.c src/lylink_client.c $(LDFLAGS)

# Cross-compile for ARM32
cross:
	$(CROSS_CC) $(CROSS_CFLAGS) -I src -o $(TARGET) src/cpctl.c src/lylink_client.c $(CROSS_LDFLAGS)

# Build deployment package (cross-compiled)
package: cross
	mkdir -p dist/cpctl/www/css dist/cpctl/www/js
	cp $(TARGET) dist/cpctl/
	cp www/index.html dist/cpctl/www/
	cp www/css/*.css dist/cpctl/www/css/
	cp www/js/*.js dist/cpctl/www/js/
	cp scripts/cpctl.sh dist/cpctl/
	chmod +x dist/cpctl/cpctl.sh
	cd dist && tar czf cpctl.tar.gz cpctl/
	@echo "Package created: dist/cpctl.tar.gz"
	@ls -la dist/cpctl.tar.gz

# Build native package (for local testing)
package-native: native
	mkdir -p dist/cpctl/www/css dist/cpctl/www/js
	cp $(TARGET) dist/cpctl/
	cp www/index.html dist/cpctl/www/
	cp www/css/*.css dist/cpctl/www/css/
	cp www/js/*.js dist/cpctl/www/js/
	cp scripts/cpctl.sh dist/cpctl/
	chmod +x dist/cpctl/cpctl.sh
	@echo "Native package built in dist/cpctl/"

clean:
	rm -f $(TARGET) $(OBJ)
	rm -rf dist

# Deploy to device (requires ssh access as root)
DEVICE_IP ?= 192.168.1.101
DEVICE_USER ?= root
DEVICE_PATH ?= /mnt/UDISK/cpctl

deploy: package
	ssh $(DEVICE_USER)@$(DEVICE_IP) "mkdir -p $(DEVICE_PATH)"
	scp dist/cpctl.tar.gz $(DEVICE_USER)@$(DEVICE_IP):/tmp/
	ssh $(DEVICE_USER)@$(DEVICE_IP) "cd $(DEVICE_PATH) && tar xzf /tmp/cpctl.tar.gz --strip-components=1"
	@echo "Deployed to $(DEVICE_IP):$(DEVICE_PATH)"
	@echo "To start: ssh $(DEVICE_USER)@$(DEVICE_IP) '$(DEVICE_PATH)/cpctl.sh start'"

# Test native build locally
test: native
	./$(TARGET) -h
