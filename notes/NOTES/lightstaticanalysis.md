# btapp HiCar Static Analysis

**Binary:** `/mnt/customer/app/btapp`
**Architecture:** ARM32 (EABI5, hard-float), stripped
**Date:** 2026-01-11

---

## 1. HiCar Service Registration

### 1.1 String Locations

| Offset | String |
|--------|--------|
| 0x9a616 | `0000fe35-0000-1000-8000-00805f9b34fb` |
| 0x9a63b | `HiCar FE35` |
| 0x9a646 | `0000fe36-0000-1000-8000-00805f9b34fb` |
| 0x9a66b | `HiCar FE36` |
| 0xb99c5 | `hicar_handler` |
| 0xb9a13 | `src/client/hicar.c` |
| 0xb9a4a | `/org/bluez/h35` |
| 0xb9a59 | `/org/bluez/h36` |

### 1.2 Registration Function

**Location:** ~0x9d0a0

```
0x9d0a0: push {r4-fp, lr}
0x9d0a4: sub sp, sp, 0x1c
...
0x9d12c: add r2, pc, r2        ; loads FE35 UUID string
...
0x9d14c: bl sym.dbus_message_unref
```

The function:
1. Loads FE35/FE36 UUID strings
2. Prepares D-Bus message arguments
3. Calls BlueZ registration functions
4. Uses D-Bus paths `/org/bluez/h35` and `/org/bluez/h36`

### 1.3 Trigger Conditions

HiCar GATT services are **NOT registered at startup**. Based on analysis:

1. **Manufacturer Data Check:** btapp has `parse_manufacturer_data` function
2. **Huawei Detection:** Strings show "Adding ManufacturerData for %04x" - checks company ID
3. **Connection Required:** Registration appears triggered by external device connection
4. **D-Bus Signal:** Likely responds to BlueZ device connection events

**Conclusion:** HiCar services require a Huawei phone connection to trigger registration. btapp validates manufacturer data (Huawei company ID 0x027D) before enabling HiCar.

---

## 2. Currently Registered Services

Services that ARE registered at startup:

| UUID | Name | Notes |
|------|------|-------|
| 0x1800 | Generic Access | Standard BLE |
| 0x1801 | Generic Attribute | Standard BLE |
| 0x180a | Device Information | Standard BLE |
| 0x1200 | PnP ID | Standard |
| 0x111e | Handsfree Audio Gateway | HFP |
| ec884348-cd41-40a2-9727-575d50bf1fd3 | Wireless iAP | CarPlay (RFCOMM Ch1) |

### 2.1 Custom UUID Analysis

The custom UUID `ec884348-cd41-40a2-9727-575d50bf1fd3`:
- Located at offset 0x98e9c in rodata
- **IDENTIFIED:** Wireless iAP (CarPlay) service
- Exposed via BR/EDR RFCOMM Channel 1 (not BLE GATT)
- **FUZZED:** Causes BT stack crash on connection (see rfcomm-crash-finding.md)

---

## 3. GATT Registration Flow

From strings analysis:

```
btd_adapter_gatt_server_start
  -> "Start GATT server in hci%d"
  -> database_add_service
  -> database_add_chrc
  -> "GATT Service added to local database"
  -> RegisterApplication (D-Bus)
  -> "GATT application registered: %s:%s"
```

HiCar-specific:
```
hicar_handler (src/client/hicar.c)
  -> Registers /org/bluez/h35, /org/bluez/h36
  -> Adds FE35, FE36 services
  -> Only triggered on Huawei device connection
```

---

## 4. Manufacturer Data Handling

```c
// Relevant strings
"parse_manufacturer_data"
"Adding ManufacturerData for %04x"
"ManufacturerData"

// Huawei company ID
0x027D (Bluetooth SIG assigned)

// Huawei manufacturer strings in binary
"HUAWEI Technologies Co., Ltd."
"HUAWEI Technologies Co., Ltd"
"Huawei Technologies Co., Ltd."
```

btapp scans for manufacturer data and checks company ID to identify Huawei phones.

---

## 5. Attempted Triggers (Failed)

| Method | Result |
|--------|--------|
| `fw_setenv ly_link_type hicar` | Set successfully, no effect |
| `touch /tmp/ly_linktype_hicar` | Created, btapp ignores |
| Spoof Huawei BLE advertisement | Device doesn't scan |
| Spoof manufacturer data (0x027D) | No detection |
| Reboot after setting hicar mode | Services not registered |

**Root cause:** btapp doesn't actively scan for phones. It waits to BE discovered by phones. HiCar registration requires:
1. Phone to discover device
2. Phone to initiate connection
3. Connection handshake validates manufacturer
4. THEN btapp registers HiCar GATT services

---

## 6. Attack Surface Assessment

**UPDATE:** SDP enumeration revealed services are exposed via BR/EDR RFCOMM, not BLE GATT.

### 6.1 RFCOMM Services (All Exposed)

| Channel | Service | UUID | Status |
|---------|---------|------|--------|
| 1 | Wireless iAP (CarPlay) | ec884348-... | **FUZZED - DoS found** |
| 2 | Android Auto | 4de17a00-... | Exposed |
| 3 | HiCar FE35 | 0000fe35-... | Exposed |
| 4 | HiCar FE36 | 0000fe36-... | Exposed |

### 6.2 Other Services

| Service | UUID | Risk |
|---------|------|------|
| HFP Audio Gateway | 0x111e | Known attack surface |
| Device Information | 0x180a | Low risk |

---

## 7. Binary Patching Options

To force HiCar registration without phone:

### Option A: Patch Registration Check
1. Find condition that gates HiCar registration
2. NOP out the check
3. Reflash via FEL mode

### Option B: Patch Startup Code
1. Add call to HiCar registration in init path
2. Force services to register at boot

### Option C: Modify D-Bus Handler
1. Patch to accept any connection as HiCar-capable
2. Remove manufacturer data validation

**Difficulty:** Medium - binary is stripped, need to locate exact check

---

## 8. Key Functions (Estimated)

| Address | Function | Purpose |
|---------|----------|---------|
| 0x9d0a0 | hicar_register_services? | Registers FE35/FE36 |
| ~0x6e0a0 | gatt_register? | Called by hicar registration |
| ~0x96634 | dbus_method_call? | D-Bus registration |

---

## 9. Next Steps

1. ~~**Fuzz custom UUID**~~ - DONE: DoS vulnerability found (see rfcomm-crash-finding.md)
2. **Investigate root cause** - Determine if crash is in btapp, BlueZ, or RTK driver
3. **Android Auto fuzzing** - Test RFCOMM channel 2
4. **HFP fuzzing** - Known vulnerable protocol
5. **RCE exploration** - Check if memory corruption is exploitable

---

## 10. Files

| Path | Description |
|------|-------------|
| `/home/nigel/autopro/dump/fs2/app/btapp` | Extracted binary (Kali) |
| `/mnt/customer/app/btapp` | Live binary (device) |
| `spinor-full.bin` | Full firmware dump |
