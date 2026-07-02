# `rcpservice` Light RE Notes (CarPlay/iAP2 transport)
Extracted from `firmware-dump/spinor-full.bin` → customer SquashFS (`/tmp/spinor/app/rcpservice`, 507,216 bytes, ARM32/musl, stripped).

## High-level takeaways
- The binary embeds `libusb`-style client code in `.text` (no dynamic symbols), driving Apple VID/PID 0x05AC:0x12A8 (constants present at offsets `0x6aa30` and `0x6a9fc`).
- CarPlay transport is handled here: device enumeration, configuration, interface/alt-setting, HID endpoint `/dev/iap` strings elsewhere in `.rodata`.
- All USB calls flow through inline libusb stubs at `0x6b878+` (open/get_device_list/config/claim_interface/set_alt/clear_halt/reset_device).

## Annotated disassembly (key path: libusb_open_device_with_vid_pid)
```armasm
; libusb_open_device_with_vid_pid (stripped) @ 0x6b9e8
6b9e8: push {r4-r7, lr}
6b9f0: mov  r6, r1              ; r6 = vendor_id
6b9f4: add  r1, sp, #4          ; out param for device list
6b9f8: mov  r4, #0
6b9fc: mov  r7, r2              ; r7 = product_id
6ba04: bl   0x6b4bc             ; libusb_get_device_list(ctx, &list)
6ba10: ldr  r0, [sp, #4]
6ba14: ldr  r4, [r0]            ; first device pointer
6ba18: cmp  r4, #0
6ba20: mov  r5, #4              ; index into device list array
6ba24: b    0x6ba3c             ; loop start
6ba28: ldr  r0, [sp, #4]
6ba2c: ldr  r4, [r0, r5]        ; next device
6ba30: add  r5, r5, #4
6ba34: cmp  r4, #0
6ba3c: add  r1, sp, #12
6ba40: mov  r0, r4
6ba44: bl   0x6d7f8             ; libusb_get_device_descriptor(dev, &desc)
6ba50: ldrh r3, [sp, #20]       ; desc.idVendor
6ba54: cmp  r3, r6              ; match vendor
6ba5c: ldrh r3, [sp, #22]       ; desc.idProduct
6ba60: cmp  r3, r7              ; match product
6ba68: mov  r0, r4
6ba6c: add  r1, sp, #8
6ba70: bl   0x6b878             ; libusb_open(dev, handle*)
6ba74: cmp  r0, #0              ; success?
6ba80: mov  r1, #1
6ba84: bl   0x6b374             ; libusb_free_device_list(list, unref=1)
6ba88: ldr  r0, [sp, #8]        ; return opened handle or NULL
6ba8c: add  sp, sp, #36
6ba90: pop  {r4-r7, pc}
```
**Use:** Enumerates all USB devices, matches against caller-supplied VID/PID (Apple 0x05AC / product 0x12A8), then opens handle via `libusb_open`. This is the entry to bind the CarPlay accessory.

## Supporting USB glue (selected)
- `0x6bf0c` `libusb_claim_interface`: claims interface N, sets bitmask in device struct, calls callback from function table at `0x4ce0+0x40`.
- `0x6c064` `libusb_set_interface_alt_setting`: validates iface/alt (<=31/<=255), requires interface already claimed (bitmask test), calls vtable slot at `0x4ce0+0x48`. This is where HID/iAP endpoints are armed.
- `0x6c124` `libusb_clear_halt`: calls vtable slot `0x4ce0+0x4c` if present (USB stall recovery on endpoint).
- `0x6c190` `libusb_reset_device`: calls vtable slot `0x4ce0+0x50` when available.
- Configuration ops (`get/set configuration`, `open`, `close`, `release`) all routed through the same vtable; this is a statically linked libusb backend.

## Constants of interest
- Apple IDs: `0x05AC` (vendor) at `0x6aa30`, `0x12A8` (product) at `0x6a9fc` in `.rodata` — likely used as defaults for CarPlay enumeration.
- Paths: `/tmp/lyrcpok`, `/dev/iap`, `/tmp/iapinfo.bin` present in `.rodata` (not disassembled here); used by higher-level logic to gate readiness and HID setup.

## Interpretation for harnessing
- To drive the CarPlay stack, hook the `libusb_open_device_with_vid_pid` call: supply 0x05AC/0x12A8 to bind the accessory and proceed through `claim_interface`/`set_interface_alt` to arm endpoints.
- The inline libusb backend uses a vtable at `0x4ce0` in `.rodata`; substituting those pointers (LD_PRELOAD / Frida) would let you redirect USB transactions for fuzzing or custom behavior without patching the whole binary.
- Since the binary is stripped and inlined with libusb, function boundaries above are reliable anchors for tracing IAP session setup. Use `0x6b9e8` (open VID/PID) and `0x6bf0c` (claim interface) as primary probe points.

## Automated function inventory (radare2 `-A`, `afl`)
- Radare2 parsed **~1,681 functions** (see `/tmp/spinor/rcpservice.afl` for full list; imports at top, `main` at `0x31898`, libusb suite at `0x6b878+`).
- CarPlay/iAP-facing imports (addresses from `.plt` stubs): `StartCarPlaySession`, `StartiAP`, `StopiAP`, `SetiAPName`, `SetiAPDataPassState`, `WriteiAPDataToHu`, `SetRiAPLogOutputFunc`, `AudioPlayerCreate/Start/Stop/Write/Destroy/DisableMusicCache/SetWriteDataCallback/SetCallbackContext`.
- Internal CarPlay helpers identified by radare symbols:
  - `sym.rcp_startNowplaying` (`0x32878`), `sym.rcp_stopNowplaying` (`0x32890`), `sym.rcp_stopIapPass` (`0x328d0`), `sym.rcp_getBTName` (`0x328a8`), `sym.rcp_doreboot` (`0x32934`).
  - `sym.run_rcpplayer` (`0x4a5c4`) and `sym.run_StartCarPlaySession` (`0x4a6f8`) – likely entry wrappers invoking the imported session/audio routines.
  - `method.CMediaChannel.*` cluster (`0x56f04`, `0x56778`, `0x5718c`) manages CarPlay audio players (create/stop/destroy).
- USB transport: full `libusb_*` client set is statically linked; key anchors include `libusb_open_device_with_vid_pid` (`0x6b9e8`), `libusb_claim_interface` (`0x6bf0c`), `libusb_set_interface_alt_setting` (`0x6c064`), `libusb_clear_halt` (`0x6c124`), `libusb_reset_device` (`0x6c190`), `libusb_control_transfer` (`0x7100c`), hotplug/pollfd helpers (`0x707c4`, etc.).
- Protocol/object runtime: C++ RTTI shows `CH264Player`, `CMediaChannel`, `Socket`, `rapidjson` allocators/documents, and DM2016 DES (`sym.dm2016_des_main_ks` at `0x6766c`), indicating JSON config parsing, custom socket client, H.264 handling, and a DES routine (potentially license/auth).
- Entry/flow: `main` (`0x31898`) is the primary dispatcher (called via `__libc_start_main`); uses the imported CarPlay/iAP and libusb surfaces above. Use `pdf @ main` in radare2 for path-specific call tracing.
