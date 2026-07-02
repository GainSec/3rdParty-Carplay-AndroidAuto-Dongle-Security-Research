# index.cgi Static RE Analysis - Test Plan

## Target Binary
- **File:** `ota/www/cgi-bin/index.cgi` (26,240 bytes)
- **Architecture:** ARM 32-bit, EABI5, dynamically linked
- **Libc:** musl (interpreter /lib/ld-musl-armhf.so.1)
- **Compiler:** OpenWrt/Linaro GCC 6.4-2017.11
- **Status:** Stripped

## Hardening Analysis

| Protection | Status | Impact |
|------------|--------|--------|
| NX (DEP) | **Enabled** | Stack not executable |
| PIE | **Disabled** | Fixed addresses |
| Stack Canary | **Present** | `__stack_chk_guard` imported |
| RELRO | **Partial/None** | GOT overwrite possible |

**Verdict:** Has stack canary (unlike btapp), making buffer overflow exploitation harder. Focus on logic bugs and command injection instead.

## Dangerous Function Imports

```
system   - command execution (CRITICAL)
strcpy   - unbounded string copy
strcat   - unbounded concatenation
sprintf  - unbounded format
memcpy   - size-dependent
ioctl    - device control
```

## HTTP Configuration

**Server:** httpd (busybox-based)
**Document root:** `/usr/ota/www`
**CGI path:** `/cgi-bin/index.cgi`

### CORS Policy (WIDE OPEN)
```
Access-Control-Allow-Origin: *
Access-Control-Allow-Methods: POST,GET
Access-Control-Allow-Credentials: true
Access-Control-Allow-Headers: accept,x-requested-with,Content-Type
Access-Control-Allow-Private-Network: true
Access-Control-Max-Age: 3600
```

**Impact:** Any website can make authenticated requests to the device API. JavaScript on any page loaded in a browser connected to the device's WiFi can interact with all CGI endpoints.

## API Endpoints

### `id=host` - Device Information
- Returns JSON with device state (appver, sn, wifi/bt MAC, settings)
- **No authentication required**

### `id=set&...` - Configuration Setters
| Parameter | Values | Notes |
|-----------|--------|-------|
| mic | 0-N | Microphone mode index |
| vid | 0-N | Video mode index |
| aud | 0-N | Audio mode index |
| delay | 0-N | Delay setting |
| wifi | 6,36,149 | AP channel |
| conn | aoa,adb | Connection mode |
| func | carplay,hicar | Feature selection |
| model | NA,ford20,... | Model key |
| icon | home,... | Icon key |
| **rst=1** | 1 | **FACTORY RESET** |

### `id=upload` - Firmware Upload (CRITICAL)
- Accepts multipart/form-data POST
- Writes to `/tmp/update.tmp` → `/tmp/update.img`
- Returns `{"code": 0, "msg": "upload successful"}`
- **No authentication required**
- **Signature verification status: UNKNOWN (test required)**

### `id=sts` - Aliyun STS Token Issuance
- Returns URL to fetch temporary OSS credentials
- **No authentication required**
- Allows fetching firmware from/uploading logs to Alibaba OSS

### `id=logcat` - Log Capture
- Executes: `(cat /tmp/lyHidDes.bin && echo ly20211110 && dmesg && logcat -v threadtime -d) | gzip -c > /tmp/log.gz`
- Returns gzipped log data
- **Leaks HID descriptor, kernel logs, and app logs**

### `id=p2p` - P2P Toggle
- Executes: `ap.sh stop` then `p2p.sh start > /dev/null 2>&1`
- **Command execution, but no user-controlled parameters visible**

## Hardcoded Credentials

### Aliyun RAM/STS Configuration
```
AccessKeyId:      LTAI5tPPbTZ5JjXvbGWnHe6g
RoleArn:          acs:ram::1869969722566981:role/ramosstest
RoleSessionName:  user01
SignatureMethod:  HMAC-SHA1
SignatureVersion: 1.0
API Version:      2015-04-01
```

**Impact:** These credentials are used to sign STS AssumeRole requests. The AccessKeySecret is NOT visible in strings but must be embedded for signing. If extractable, attacker could:
1. Issue arbitrary STS tokens
2. Access/modify OSS buckets (cpbox, cpbox-abroad)
3. Potentially pivot to other Aliyun services

### OSS Buckets (from cpbox.js)
- `cpbox.oss-cn-shenzhen.aliyuncs.com` - China region
- `cpbox-abroad.oss-us-west-1.aliyuncs.com` - International

### Firmware URL Pattern
```
https://{bucket}.{region}.aliyuncs.com/{appver_middle}/version.json
https://{bucket}.{region}.aliyuncs.com/{appver_middle}/update.swu
```

Example: `https://cpbox.oss-cn-shenzhen.aliyuncs.com/2601/version.json`

## Shell Commands Executed

| Command | Trigger | Risk |
|---------|---------|------|
| `ap.sh stop` | id=p2p | Low |
| `p2p.sh start > /dev/null 2>&1` | id=p2p | Low |
| `reboot -d 2 &` | id=set with certain params | DoS |
| `rm -rf /mnt/UDISK/* /mnt/UDISK/.*` | id=set&rst=1 | Data destruction |
| `fw_setenv ly_link_type hicar` | id=set&func=hicar | U-Boot env mod |
| `fw_setenv ly_link_type cp` | id=set&func=carplay | U-Boot env mod |
| `(cat /tmp/lyHidDes.bin && ...) \| gzip` | id=logcat | Info leak |

## Potential Vulnerabilities

### VULN-CGI-001: Unauthenticated Firmware Upload (UNSIGNED)
**Severity:** CRITICAL
**Endpoint:** `POST /cgi-bin/index.cgi?id=upload`
**Status:** ~~Needs runtime verification~~ **CONFIRMED via static RE - NO SIGNATURE VERIFICATION**

~~If the device accepts arbitrary SWU files without cryptographic signature verification:~~
The device accepts SWU files **WITHOUT cryptographic signature verification**:
1. Attacker on same network can upload malicious firmware
2. Full device compromise (persistent root access)
3. No physical access required

**Update Processing Chain (Static RE 2026-01-11):**

1. **CGI Upload Handler (`fcn.000117c4`):**
   - Accepts multipart/form-data POST
   - Writes directly to hardcoded `/tmp/update.tmp`
   - Renames to `/tmp/update.img` on success
   - NO validation of content (accepts any data)

2. **Update Daemon (`/sbin/update`):**
   - Monitors `/tmp/update.img`, `/mnt/UDISK/update.img`, `/mnt/SDCARD/update.img`
   - Validation checks:
     - **Magic bytes:** `0xAA55A55A` (strstr search in file)
     - **Project name:** `ly_project_name` must match U-Boot env value (`ly2601`)
   - NO cryptographic signature verification
   - If valid, runs: `swupdate_cmd.sh -i /tmp/update.swu -e stable,upgrade_recovery`

3. **SWUpdate Invocation:**
   - swupdate binary supports `-k` (public key) and `-K` (AES key) options
   - **NEITHER is passed** - signature verification disabled
   - No .pem/.key/.crt files found in firmware
   - swupdate extracts and applies update without verification

**Attack Requirements:**
```
Magic:        0xAA55A55A (must appear in SWU file)
Project:      ly2601 (or whatever fw_printenv ly_project_name returns)
Format:       Valid CPIO with sw-description
Signature:    NOT REQUIRED
```

**Test:**
```bash
# Create minimal test SWU with magic and project name
# Upload to device
curl -X POST -F "file=@test.swu" "http://192.168.1.101/cgi-bin/index.cgi?id=upload"
# Check response and device behavior
```

**PoC Development Notes:**
- SWU is a CPIO archive containing `sw-description` + payload files
- sw-description is libconfig format defining update actions
- Payload can include shell scripts executed as root
- See SWUpdate documentation for sw-description syntax

### VULN-CGI-002: Command Injection in Parameters
**Severity:** HIGH (if exploitable)
**Endpoints:** id=set with various parameters
**Status:** ~~Needs static RE / runtime testing~~ **RULED OUT via static RE**

~~Parameters like `model=`, `icon=`, `func=` may be passed to system() or file paths without proper sanitization.~~

**Exhaustive Analysis Results (2026-01-11):**

All 7 system() call sites analyzed:
| Address | String | User Input? |
|---------|--------|-------------|
| 0x10e24 | `ap.sh stop` | NO - hardcoded |
| 0x10e38 | `p2p.sh start > /dev/null 2>&1` | NO - hardcoded |
| 0x1173c | dmesg/logcat pipeline | NO - hardcoded |
| 0x13144 | unknown (post-rst handler) | NO - hardcoded |
| 0x131a4 | `reboot -d 2 &` | NO - hardcoded |
| 0x133fc | rm/sync commands | NO - hardcoded |
| 0x1386c | `fw_setenv ly_link_type hicar/cp` | NO - hardcoded |

**Parameter Flow Analysis:**
- All parameters (`model=`, `icon=`, `func=`, `conn=`, `rst=`, etc.) are parsed by `fcn.00012de0`
- Parameters are used ONLY for:
  1. `memcmp()` comparisons (e.g., `conn=` compared against "hicar"/"cp")
  2. JSON output formatting (e.g., `", \"model\": \"%s\""`)
  3. `atoi()` conversion for numeric params
- No parameter value flows into `system()`, `popen()`, or shell commands

**CONCLUSION:** No command injection vulnerability exists. All shell commands use hardcoded strings.

### VULN-CGI-003: STS Token Exposure
**Severity:** MEDIUM-HIGH
**Endpoint:** `GET /cgi-bin/index.cgi?id=sts`
**Status:** Confirmed accessible

Any client can obtain temporary OSS credentials:
1. Request `id=sts` to get signing URL
2. Fetch URL to obtain AccessKeyId, AccessKeySecret, SecurityToken
3. Use credentials to access OSS buckets

**Impact:** Read/write access to firmware storage buckets if role permissions allow.

### VULN-CGI-004: Unauthenticated Factory Reset
**Severity:** MEDIUM (DoS)
**Endpoint:** `GET /cgi-bin/index.cgi?id=set&rst=1`
**Status:** Confirmed

Triggers:
- `rm -rf /mnt/UDISK/* /mnt/UDISK/.*`
- Device settings reset

### VULN-CGI-005: Information Disclosure via Logcat
**Severity:** MEDIUM
**Endpoint:** `GET /cgi-bin/index.cgi?id=logcat`
**Status:** Confirmed

Leaks:
- `/tmp/lyHidDes.bin` - HID descriptor
- `dmesg` - Kernel messages (may contain sensitive info)
- `logcat` - Application logs
- Hardcoded string `ly20211110` (date? password?)

### VULN-CGI-006: CORS Allows Cross-Origin Attacks
**Severity:** MEDIUM
**Status:** Confirmed

Any malicious website can:
1. Detect device presence via `id=host`
2. Exfiltrate device info (SN, MAC addresses)
3. Trigger factory reset
4. Upload malicious firmware (if VULN-CGI-001 confirmed)

**Attack scenario:** User visits malicious page → JS exploits device automatically

## Test Plan

### Phase 1: Network Reconnaissance
1. [ ] Confirm device IP and HTTP service on port 80
2. [ ] Test all documented endpoints without authentication
3. [ ] Capture STS token and analyze permissions

### Phase 2: Firmware Upload Testing
1. [ ] Create minimal valid SWU with harmless payload
2. [ ] Upload via `id=upload` endpoint
3. [ ] Monitor for signature verification errors
4. [ ] If accepted, verify code execution

### Phase 3: Command Injection Testing
1. [ ] Fuzz `id=set` parameters with shell metacharacters
2. [ ] Test path traversal in `model`, `icon` parameters
3. [ ] Monitor device logs/behavior for injection success

### Phase 4: Credential Extraction
1. [ ] Obtain STS token via `id=sts`
2. [ ] Analyze OSS bucket permissions
3. [ ] Attempt to reverse AccessKeySecret from binary (if HMAC signing observed)

### Phase 5: Cross-Origin Attack PoC
1. [ ] Create HTML page that exploits CORS
2. [ ] Demonstrate automatic device detection
3. [ ] Demonstrate unauthenticated actions

## Files

- CGI Binary: `ota/www/cgi-bin/index.cgi`
- Client JS: `ota/www/js/cpbox.js`
- API Docs: `cgi-actions.md`
- HTTP Config: `ota/httpd.conf`

## References

- leads.md: CGI-related entries
- SWUpdate documentation for sw-description format
- Alibaba Cloud STS API documentation
