# cpctl-cli - CarPlay Control CLI

Standalone command-line interface for controlling CarPlay via the lylink protocol.

## Overview

cpctl-cli connects directly to `lylinkapp` on the MAYTON Pro2 dongle via TCP port 8299. It bypasses the need for HTTP/web interface and provides interactive control of CarPlay functions.

## Location

**Windows box path:**
```
<WINDOWS_AUTOPRO_DIR>\cpctl\cpctl-cli
```

**WSL path:**
```
<WSL_AUTOPRO_DIR>/cpctl/cpctl-cli
```

## Requirements

- Windows box connected to dongle WiFi hotspot (`MAYTON_Pro2-3C48`)
- Dongle powered on with lylinkapp running
- WSL or Linux environment to run the binary

## Usage

```bash
./cpctl-cli [-t host] [-p port]
```

| Option | Default | Description |
|--------|---------|-------------|
| `-t` | 192.168.1.101 | lylinkapp host (dongle IP) |
| `-p` | 8299 | lylinkapp port |
| `-h` | - | Show help |

### Interactive Mode

```bash
cd <WSL_AUTOPRO_DIR>/cpctl
./cpctl-cli -t 192.168.1.101
```

### Scripted Mode

```bash
echo -e "home\nplay\nquit" | ./cpctl-cli -t 192.168.1.101
```

## Commands

### Navigation
| Command | Description |
|---------|-------------|
| `home` | Press home button |
| `back` | Press back button |

### Media
| Command | Description |
|---------|-------------|
| `play` | Play/resume media |
| `pause` | Pause media |
| `next` | Next track |
| `prev` | Previous track |

### Siri
| Command | Description |
|---------|-------------|
| `siri` | Activate Siri |
| `siri-stop` | Deactivate Siri |

### Phone
| Command | Description |
|---------|-------------|
| `answer` | Answer incoming call |
| `hangup` | Hang up call |

### Knob Control
| Command | Description |
|---------|-------------|
| `left [n]` | Rotate knob left (n times, default 1) |
| `right [n]` | Rotate knob right (n times, default 1) |
| `click` | Press knob |

### Touch Input
| Command | Description |
|---------|-------------|
| `tap X Y` | Tap at coordinates (0-800, 0-480) |
| `swipe X1 Y1 X2 Y2` | Swipe from (X1,Y1) to (X2,Y2) |

### Session Control
| Command | Description |
|---------|-------------|
| `fg` | Bring CarPlay to foreground |
| `bg` | Send CarPlay to background |

### Utility
| Command | Description |
|---------|-------------|
| `status` | Show connection status |
| `reconnect` | Reconnect to lylinkapp |
| `help` | Show command help |
| `quit` / `exit` / `q` | Exit CLI |

## Examples

**Basic session:**
```
$ ./cpctl-cli -t 192.168.1.101
CarPlay Control CLI
Connecting to 192.168.1.101:8299...
Connected! Type 'help' for commands.

cpctl> home
OK
cpctl> play
OK
cpctl> tap 400 240
OK
cpctl> quit
```

**Swipe to scroll:**
```
cpctl> swipe 400 300 400 100
OK
```

**Rotate knob 5 times:**
```
cpctl> right 5
OK
```

## Technical Details

- **Protocol:** lylink over TCP
- **Port:** 8299
- **Binary:** ELF 64-bit x86-64, dynamically linked (glibc)
- **Size:** 23KB
- **Built with:** GCC on Debian Bullseye

## Source Files

| File | Description |
|------|-------------|
| `cpctl-cli.c` | CLI application source |
| `src/lylink_client.c` | lylink protocol implementation |
| `src/lylink_client.h` | Client header |
| `src/lylink_protocol.h` | Protocol definitions |

## Building

```bash
docker run --rm -v "$(pwd):/src" -w /src debian:bullseye sh -c \
  'apt-get update -qq && apt-get install -y -qq gcc libc-dev >/dev/null 2>&1 && \
   gcc -Wall -O2 -I src -o cpctl-cli cpctl-cli.c src/lylink_client.c'
```
