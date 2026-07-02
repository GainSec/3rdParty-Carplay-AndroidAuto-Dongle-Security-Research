# CarPlay Music Playback Pipeline (Authenticated Pair)

Context: Phone and head unit are already paired/trusted. Binary: `/mnt/customer/app/rcpservice` (from `firmware-dump/spinor-full.bin`), orchestrated by `lylinkapp`.

## Flow
1) **USB/iAP bring-up**
   - Adapter enumerates as Apple 05ac:12a8. `rcpservice` opens via `libusb_open_device_with_vid_pid` → `libusb_claim_interface`/`libusb_set_interface_alt_setting` → arms HID `/dev/iap` endpoints.
   - iAP init calls: `StartiAP`, `SetiAPName`, `SetiAPDataPassState`, `SetRiAPLogOutputFunc`; HID writes via `WriteiAPDataToHu`.

2) **Session start**
   - `StartCarPlaySession` invoked; helpers `run_StartCarPlaySession`/`run_rcpplayer` initialize media/control.
   - Readiness signaled via `/tmp/lyrcpok` to `lylinkapp`; head unit now shows CarPlay UI rendered by the phone.

3) **Video path**
   - Phone renders UI → streams H.264. `rcpservice` feeds `CH264Player`/`CMediaChannel` (H.264 symbols present) to deliver frames to the head unit display channel.

4) **Audio path**
   - `CMediaChannel` creates/starts `AudioPlayer` (`AudioPlayerCreate`/`SetCallbackContext`/`SetWriteDataCallback`/`Start`).
   - PCM frames from phone are written via `AudioPlayerWrite`; caching can be disabled via `AudioPlayerDisableMusicCache`.
   - Stop/pause handled by `AudioPlayerStop` and `rcp_stopNowplaying`/`rcp_stopIapPass`.

5) **Control loop**
   - Touch/HID from head unit → `/dev/iap` → phone; phone updates UI/audio streams.
   - USB health: `libusb_clear_halt` for stalls, `libusb_reset_device` if needed. Interface/alt-setting changes via `libusb_set_interface_alt_setting`.
   - Orchestration: `lylinkapp` monitors `/tmp/lyrcpok` and session state but transport/HID/audio stay inside `rcpservice`.

## Key anchors (rcpservice)
- USB: `libusb_open_device_with_vid_pid` (`0x6b9e8`), `libusb_claim_interface` (`0x6bf0c`), `libusb_set_interface_alt_setting` (`0x6c064`), `libusb_clear_halt` (`0x6c124`), `libusb_reset_device` (`0x6c190`), `libusb_control_transfer` (`0x7100c`).
- CarPlay/iAP imports: `StartCarPlaySession`, `StartiAP`, `StopiAP`, `SetiAPName`, `SetiAPDataPassState`, `WriteiAPDataToHu`, `SetRiAPLogOutputFunc`.
- Media helpers: `run_StartCarPlaySession` (`0x4a6f8`), `run_rcpplayer` (`0x4a5c4`), `CMediaChannel` methods (`0x56f04`, `0x56778`, `0x5718c`), H.264 player symbols (`CH264Player.*`).
- Now-playing control: `rcp_startNowplaying` (`0x32878`), `rcp_stopNowplaying` (`0x32890`), `rcp_stopIapPass` (`0x328d0`), `rcp_getBTName` (`0x328a8`), `rcp_doreboot` (`0x32934`).
