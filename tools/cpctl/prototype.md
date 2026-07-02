# cpctl - CarPlay Web Control Service

Web service on port 8888 with GUI for full CarPlay control, accessible from devices on the dongle's hotspot.

## Current Status

**Deployed and Running** on MAYTON Pro2 dongle.

- **Web Interface:** `http://192.168.1.101:8888`
- **API Status:** `http://192.168.1.101:8888/api/status`
- **Binary:** `/mnt/UDISK/cpctl/cpctl` (900KB, ARM32 static)
- **Web Files:** `/mnt/UDISK/cpctl/www/`

### Manual Start (after reboot)
```bash
# From Kali (connected to MAYTON_Pro2-3C48 hotspot)
echo "cd /mnt/UDISK/cpctl && ./cpctl &" | nc 192.168.1.101 4444
```

### Verify Running
```bash
echo "netstat -tlnp | grep 8888" | nc 192.168.1.101 4444
# Should show: cpctl listening on 0.0.0.0:8888
```

## Project Structure

```
cpctl/
├── Makefile              # Build system (native + ARM32 cross-compile)
├── cpctl                 # Native binary (~143KB)
├── src/
│   ├── cpctl.c           # Main server (civetweb HTTP + API handlers)
│   ├── lylink_client.c/h # Protocol client for lylinkapp:8299
│   ├── lylink_protocol.h # Protocol definitions (channels, commands)
│   └── civetweb.*        # Embedded HTTP server
├── www/
│   ├── index.html        # Touch pad + controls GUI
│   ├── css/cpctl.css     # Dark theme styling
│   ├── css/weui.min.css  # WeUI framework
│   └── js/cpctl.js       # Touch handling + API client
└── scripts/
    ├── cpctl.sh          # Startup script for device
    └── lylink_tester.py  # Protocol tester for Kali
```

## Architecture

```
+-------------------+     +-------------------+     +-------------------+
| Web Browser       | --> | cpctl (port 8888) | --> | lylinkapp:8299    |
| (Phone/Tablet)    |     | (civetweb + API)  |     | (binary protocol) |
+-------------------+     +-------------------+     +-------------------+
```

## API Endpoints

| Endpoint | Method | Purpose |
|----------|--------|---------|
| `/api/status` | GET | Connection state + display dimensions |
| `/api/touch` | POST | Touch events `{x, y, action, finger}` |
| `/api/siri` | POST | Siri `{action: "start"\|"stop"}` |
| `/api/media` | POST | `{action: "play"\|"pause"\|"next"\|"prev"}` |
| `/api/volume` | POST | `{level: 0-100}` |
| `/api/session` | POST | `{action: "start"\|"stop"\|"restart"}` |
| `/api/knob` | POST | `{direction, clicks}` |
| `/api/phone` | POST | `{action: "answer"\|"hangup"}` |
| `/api/nav` | POST | `{action: "home"\|"back"}` |

## Protocol Details

**lylinkapp:8299 packet format (v4):**
```c
struct lylink_packet {
    uint32_t channel;   // cmd=0, vid=1, auo=2, rec=3, key=4, hid=5
    uint32_t command;   // action ID
    uint32_t length;    // payload length
    uint8_t  payload[];
};
```

Key channels:
- Channel 0 (`cmd`): Session control (foreground, background)
- Channel 4 (`key`): Touch/input events
- Channel 5 (`hid`): Siri, telephony, media, navigation

## GUI Layout

```
+------------------------------------------+
|  CARPLAY CONTROL        [Status: ●]      |
+------------------------------------------+
|  +------------------------------------+  |
|  |         TOUCH PAD                  |  |
|  |    (tap, swipe, multi-touch)       |  |
|  +------------------------------------+  |
|                                          |
|  [SIRI]     [HOME]     [BACK]            |
|                                          |
|  [<<] [PLAY/PAUSE] [>>]    VOL [---●--]  |
|                                          |
|  KNOB: [◀] [●] [▶]                       |
|                                          |
|  Phone: [Answer] [Hangup]                |
|  Session: [Start] [Stop] [Restart]       |
+------------------------------------------+
```

## Build Instructions

### Native Build (for testing)
```bash
make native
./cpctl -h
```

### Cross-compile for ARM32 (requires musl toolchain)
```bash
# Install musl-cross toolchain first
make cross
# or build full package:
make package
```

### Build Native Package
```bash
make package-native
```

## Deployment

Target: `/mnt/UDISK/cpctl/` (user-writable, survives reboots)

### Manual Deployment
```bash
# Build package
make package

# Copy to device
scp dist/cpctl.tar.gz root@192.168.1.101:/tmp/

# SSH to device and extract
ssh root@192.168.1.101
mkdir -p /mnt/UDISK/cpctl
cd /mnt/UDISK/cpctl
tar xzf /tmp/cpctl.tar.gz --strip-components=1
```

### Using Makefile
```bash
make deploy DEVICE_IP=192.168.1.101
```

### Startup Integration

Add to `/mnt/UDISK/app/lyLink.sh` (or similar startup script):
```sh
/mnt/UDISK/cpctl/cpctl.sh start &
```

## Usage

### Start Service on Device
```bash
ssh root@192.168.1.101 '/mnt/UDISK/cpctl/cpctl.sh start'
```

### Access Web Interface
Open browser to: `http://192.168.1.101:8888`

### Service Management
```bash
/mnt/UDISK/cpctl/cpctl.sh start    # Start service
/mnt/UDISK/cpctl/cpctl.sh stop     # Stop service
/mnt/UDISK/cpctl/cpctl.sh restart  # Restart service
/mnt/UDISK/cpctl/cpctl.sh status   # Check status
/mnt/UDISK/cpctl/cpctl.sh log      # View logs
```

## Testing

### Protocol Validation from Kali
```bash
# Copy tester to Kali
scp scripts/lylink_tester.py kali:~/

# SSH to Kali and run interactive mode
ssh kali
python3 lylink_tester.py --host 192.168.1.101 --mode interactive

# Or run specific tests
python3 lylink_tester.py --host 192.168.1.101 --mode test-touch
python3 lylink_tester.py --host 192.168.1.101 --mode test-media
python3 lylink_tester.py --host 192.168.1.101 --mode test-all
```

### API Testing with curl
```bash
# Check status
curl http://192.168.1.101:8888/api/status

# Send tap
curl -X POST http://192.168.1.101:8888/api/touch \
  -H "Content-Type: application/json" \
  -d '{"x":400,"y":240,"action":"tap"}'

# Media controls
curl -X POST http://192.168.1.101:8888/api/media \
  -d '{"action":"play"}'

# Siri
curl -X POST http://192.168.1.101:8888/api/siri \
  -d '{"action":"start"}'
```

## Risks & Mitigations

| Risk | Mitigation |
|------|------------|
| Protocol not fully reversed | Start with proven commands, iterate |
| Touch coordinate mapping | Add calibration mode to GUI if needed |
| Session instability | Reconnect logic with backoff |
| Device safety | Deploy only to /mnt/UDISK, never modify rootfs |
