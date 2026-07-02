# CarPlay Library Actions (`libcarplay.so`)
Source: `/tmp/spinor/app/libcarplay.so` (extracted from `firmware-dump/spinor-full.bin`), exports enumerated via `nm -D`.

## Session lifecycle
- `CreateCarPlay`, `StartCarPlay`, `StopCarPlay`, `DestroyCarPlay`, `UpdateCarPlayService`
- `ConnectOnlineDevice`, `DisconnectActivedDevice`, `RequestOnlineDevices`

## Mode/state control
- `ChangeAppState`, `ChangeModes`, `ChangeResourceMode`, `GetModeState`, `SendChangeModeRawdata`

## Input / HID / UI
- Touch: `SendTouch`, `SendTouchWithUUID`, `SendMultTouchWithUUID`, `SendHIDData`
- Siri/telephony/consumer: `SendSiriAction`, `SendTelephonyAction`, `SendComsumerAction`
- Knob: `SendKnobAction`, `SendKnobEvent`, `EnableKnob`
- UI prompts: `RequestUI`, `RequestCallNumUI`, `EnableTouchScreen`, `SetLimitedUI`, `SetLimitedUIEnable`, `SetNightMode`, `SetRightHandDrive`

## Audio
- Ownership: `BorrowMainAudio`, `UnborrowMainAudio`, `TakeMainAudio`, `UntakeMainAudio`
- Playback: `StopAudio`, `DuckAudio`, `UnduckAudio`, `SetAudioPlayer`, `SetAudioVolume`
- Rates/formats: `ForceSetMusicSamplerate`, `ForceSetAltAudioSamplerate`, `DisableHUAudioFormat`, `UpdateHUSamplerate`

## Video / display
- Screen ownership: `BorrowScreen`, `UnborrowScreen`, `TakeScreen`, `UntakeScreen`
- Transport: `SetVideoPlayerOutputFormat`, `SendForceKeyFrame`, `SendiAPMessage`

## Branding / assets
- Icons/branding: `SetOEMIconPath`, `SetOEMIconsPath`, `SetOEMIconVisible`, `SetOemIconBuf`, `SetOemIconsBuf`, `SetCarPlayKeyChainPath`, `SetInfoFile`

## Delegates / logging
- `SetDelegate`, `SetControllerEventDelegate`, `SetCPLogPrintFunc`, `SetScreenPlayer`, `SetAudioPlayer`, `SetFilterRcpName`

## Identity / config
- `SetBTId`, `SetDeviceId`, `SetCPI2CAddr`, `SetLimitedUIEnable`, `EnableTouchScreen`, `EnableKnob`, `SetRightHandDrive`
