# cpcp Makefile
# CarPlay Control via libcarplay.so (Direct Mode)
# Cross-compile for ARM32 (target device) or native build for testing

# Native build by default
CC ?= gcc
CFLAGS = -Wall -Wextra -O2 -DNDEBUG
LDFLAGS = -lpthread -ldl

# Civetweb defines
CFLAGS += -DUSE_WEBSOCKET=1 -DNO_SSL=1 -DNO_CGI=1 -DNO_FILES

# Source files
SRC = src/cpcp.c src/libcp_wrapper.c
TARGET = cpcp

# Cross-compilation for ARM32 (device uses glibc, not musl)
# Use arm-linux-gnueabihf for devices with hardware float
CROSS_CC = arm-linux-gnueabihf-gcc
CROSS_CFLAGS = $(CFLAGS)
CROSS_LDFLAGS = $(LDFLAGS)

# Static build option (may not work if device glibc differs)
CROSS_CC_STATIC = arm-linux-musleabihf-gcc
CROSS_CFLAGS_STATIC = $(CFLAGS) -static
CROSS_LDFLAGS_STATIC = -static -lpthread -ldl

.PHONY: all clean native cross cross-static deploy test package package-native

all: native

# Native build (for local testing on macOS/Linux)
native: $(TARGET)

$(TARGET): $(SRC) src/civetweb.c src/civetweb.h src/libcp_wrapper.h
	$(CC) $(CFLAGS) -I src -o $@ src/cpcp.c src/libcp_wrapper.c $(LDFLAGS)

# Cross-compile for ARM32 (dynamic linking - recommended)
cross:
	$(CROSS_CC) $(CROSS_CFLAGS) -I src -o $(TARGET) src/cpcp.c src/libcp_wrapper.c $(CROSS_LDFLAGS)

# Cross-compile for ARM32 (static linking - fallback if dynamic fails)
cross-static:
	$(CROSS_CC_STATIC) $(CROSS_CFLAGS_STATIC) -I src -o $(TARGET) src/cpcp.c src/libcp_wrapper.c $(CROSS_LDFLAGS_STATIC)

# Build deployment package (cross-compiled)
package: cross
	mkdir -p dist/cpcp/www/css dist/cpcp/www/js
	cp $(TARGET) dist/cpcp/
	cp www/index.html dist/cpcp/www/
	cp www/css/*.css dist/cpcp/www/css/
	cp www/js/*.js dist/cpcp/www/js/
	cp scripts/cpcp.sh dist/cpcp/
	chmod +x dist/cpcp/cpcp.sh
	cd dist && tar czf cpcp.tar.gz cpcp/
	@echo "============================================"
	@echo "Package created: dist/cpcp.tar.gz"
	@ls -la dist/cpcp.tar.gz
	@echo "============================================"

# Build native package (for local testing)
package-native: native
	mkdir -p dist/cpcp/www/css dist/cpcp/www/js
	cp $(TARGET) dist/cpcp/
	cp www/index.html dist/cpcp/www/
	cp www/css/*.css dist/cpcp/www/css/
	cp www/js/*.js dist/cpcp/www/js/
	cp scripts/cpcp.sh dist/cpcp/
	chmod +x dist/cpcp/cpcp.sh
	@echo "Native package built in dist/cpcp/"

clean:
	rm -f $(TARGET)
	rm -rf dist

# Deploy to device (requires ssh access as root)
DEVICE_IP ?= 192.168.1.101
DEVICE_USER ?= root
DEVICE_PATH ?= /mnt/UDISK/cpcp

deploy: package
	@echo "Stopping lylinkapp on device..."
	-ssh $(DEVICE_USER)@$(DEVICE_IP) "killall lylinkapp 2>/dev/null"
	@echo "Creating directory..."
	ssh $(DEVICE_USER)@$(DEVICE_IP) "mkdir -p $(DEVICE_PATH)"
	@echo "Uploading package..."
	scp dist/cpcp.tar.gz $(DEVICE_USER)@$(DEVICE_IP):/tmp/
	@echo "Extracting..."
	ssh $(DEVICE_USER)@$(DEVICE_IP) "cd $(DEVICE_PATH) && tar xzf /tmp/cpcp.tar.gz --strip-components=1"
	@echo "============================================"
	@echo "Deployed to $(DEVICE_IP):$(DEVICE_PATH)"
	@echo ""
	@echo "IMPORTANT: lylinkapp has been stopped!"
	@echo ""
	@echo "To start cpcp:"
	@echo "  ssh $(DEVICE_USER)@$(DEVICE_IP) '$(DEVICE_PATH)/cpcp.sh start'"
	@echo ""
	@echo "To access web interface:"
	@echo "  http://$(DEVICE_IP):8890"
	@echo "============================================"

# Quick deploy (skip rebuild if binary exists)
deploy-quick:
	@if [ ! -f dist/cpcp.tar.gz ]; then \
		echo "Package not found, building..."; \
		$(MAKE) package; \
	fi
	-ssh $(DEVICE_USER)@$(DEVICE_IP) "killall lylinkapp 2>/dev/null"
	ssh $(DEVICE_USER)@$(DEVICE_IP) "mkdir -p $(DEVICE_PATH)"
	scp dist/cpcp.tar.gz $(DEVICE_USER)@$(DEVICE_IP):/tmp/
	ssh $(DEVICE_USER)@$(DEVICE_IP) "cd $(DEVICE_PATH) && tar xzf /tmp/cpcp.tar.gz --strip-components=1"
	@echo "Deployed. Start with: ssh $(DEVICE_USER)@$(DEVICE_IP) '$(DEVICE_PATH)/cpcp.sh start'"

# Start cpcp on device (also stops lylinkapp)
start:
	-ssh $(DEVICE_USER)@$(DEVICE_IP) "killall lylinkapp 2>/dev/null"
	ssh $(DEVICE_USER)@$(DEVICE_IP) "$(DEVICE_PATH)/cpcp.sh start"
	@echo "cpcp started on http://$(DEVICE_IP):8890"

# Stop cpcp on device
stop:
	ssh $(DEVICE_USER)@$(DEVICE_IP) "$(DEVICE_PATH)/cpcp.sh stop"

# View logs
logs:
	ssh $(DEVICE_USER)@$(DEVICE_IP) "$(DEVICE_PATH)/cpcp.sh log"

# Check status
status:
	ssh $(DEVICE_USER)@$(DEVICE_IP) "$(DEVICE_PATH)/cpcp.sh status"

# Test native build locally (will fail to load libcarplay.so)
test: native
	./$(TARGET) -h

# Restore lylinkapp (for when you want normal CarPlay back)
restore-lylinkapp:
	ssh $(DEVICE_USER)@$(DEVICE_IP) "$(DEVICE_PATH)/cpcp.sh stop 2>/dev/null; killall cpcp 2>/dev/null; /tmp/spinor/app/lylinkapp &"
	@echo "lylinkapp restored"
