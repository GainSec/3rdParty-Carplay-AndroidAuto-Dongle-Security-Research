# Detailed Plan: Inject Custom Video via CarPlay Stack

Goal: Use a harness/shim to run `/mnt/customer/app/rcpservice` (from `firmware-dump/spinor-full.bin`) and replace phone-rendered CarPlay visuals with custom video, keeping head-unit authentication intact.

## 1) Environment setup
- Stage binaries: copy `rcpservice`, `libcarplay.so`, `librcarplay.so`, `libriap2.so`, `libiap.so`, `liblylink*`, and required deps into a runnable tree (`/tmp/app`).
- Runtime options:
  - On-device: run `rcpservice` directly with `LD_PRELOAD` shim.
  - Off-device: use `qemu-arm`/armhf chroot to run the ARM/musl stack; set `LD_LIBRARY_PATH=/tmp/app`.

## 2) Shim design (ARM/musl, LD_PRELOAD)
- Export wrappers for libusb entrypoints (`libusb_open_device_with_vid_pid`, `libusb_claim_interface`, `libusb_set_interface_alt_setting`, `libusb_control_transfer`) to monitor session bring-up and capture vtable pointers.
- Hook libcarplay exports used for delegation/control: `SetScreenPlayer`, `SetAudioPlayer`, `BorrowScreen`, `TakeScreen`, `SendForceKeyFrame`, `SendiAPMessage`, `StartCarPlay`, `StartCarPlaySession`, `StopCarPlay`, `SetDelegate`, `SetControllerEventDelegate`.
- Shim init flow:
  - dlsym(RTLD_NEXT) all originals.
  - Watch for `libusb_open_device_with_vid_pid` success on VID:PID 05ac:12a8; mark “USB ready.”
  - Watch for `StartCarPlay`/`StartCarPlaySession`; mark “session ready.” Optionally wait for `/tmp/lyrcpok` if running with `lylinkapp`.

## 3) Custom delegates
- Screen delegate: implement callbacks that ignore incoming phone frames; instead feed H.264 from our source (file or ffmpeg pipe). Use `SetScreenPlayer` to install our callbacks and `SendForceKeyFrame`/`SendiAPMessage` to push IDR frames when needed. Use `BorrowScreen`/`TakeScreen` to seize display ownership.
- Audio delegate: implement minimal `AudioPlayer*` callbacks to play silence or custom PCM via `SetAudioPlayer`; respect volume/duck events (`DuckAudio`/`UnduckAudio`).
- Touch control: optionally fire `SendTouch`/`SendTouchWithUUID` to simulate UI actions (e.g., keep session alive).

## 4) Orchestration script
- Launch `rcpservice` with `LD_PRELOAD=/path/to/shim.so` and `LD_LIBRARY_PATH` pointing to staged libs.
- Wait for “session ready” flag, then start feeding H.264 bitstream to the screen delegate (e.g., `ffmpeg -re -i video.mp4 -c:v copy -f h264 /tmp/shim_pipe`).
- Handle reconnects: if USB resets (`libusb_reset_device`), re-install delegates and restart stream.

## 5) Validation
- Connect head unit and phone; start harness; verify CarPlay session displays injected video instead of phone UI.
- Adjust bitrate/resolution if stalls occur; test duck/unduck behavior and touch passthrough.

## Notes
- Do not alter authentication; rely on existing pairing. All changes are runtime hooks via `LD_PRELOAD`—no firmware patching required.
- If on-device, ensure writable path for shim and video source (e.g., `/mnt/UDISK` or `/tmp`).***
