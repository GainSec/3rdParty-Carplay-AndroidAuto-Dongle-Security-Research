# RFCOMM Fuzz Test Plan — Wireless CarPlay Adapter

## Scope
- Target: Wireless adapter BT RFCOMM services (BR/EDR).
- Known channels: 1 (Wireless iAP/CarPlay UUID d31fbf50-5d57-2797-a240-41cd484388ec), 2 (Wireless Android Auto UUID 4de17a00-52cb-11e6-bdf4-0800200c9a66), 7 (Hands-Free RFCOMM).
- Host: Kali box; leave eth0 untouched.

## Objectives
- Find crashes/hangs or unexpected responses on RFCOMM channels 1/2/7 via malformed/layer-violating payloads.
- Exercise higher-layer behavior if banner/handshake is visible (capture responses).
- Record all actions/evidence in /home/nigel/autopro.

## Safety / Prep
- Ensure adapter is paired/trusted and connectable (already bonded).
- Make sure no airodump/btmon from prior runs is alive: `pkill btmon; pkill airodump-ng; pkill -f rfcomm-fuzz`.
- Keep captures and logs in /home/nigel/autopro; avoid /tmp bloat.
- Monitoring: `dmesg -w` in a separate shell to observe kernel/USB errors.

## Tooling
- Python3 + pybluez (python3-bluez) for RFCOMM sockets.
- btmon capture during fuzz to log BT link-layer events.
- Optional L2CAP stress: `l2ping -s 600 -f <MAC>` and `l2test -r <MAC>` (short duration).

## Fuzz Plan
1) **Baseline connect probes**
   - Attempt RFCOMM connect to channels 1/2/7; log success/failure and any banner/response.
2) **Malformed length/payload cases (per channel)**
   - Send overlong frames (e.g., 4–8 KB of random/structured data).
   - Send minimal/empty payloads.
   - Send repeated 0xFF/0x00 patterns, incremental byte sweeps.
   - Send truncated handshake-like strings (e.g., partial NMEA/HFP, partial plist/HTTP if observed).
3) **State/flow fuzz**
   - Open/close rapidly (connect, write small payload, close) in a loop to stress state.
   - Keep-alive spam: repeated small frames at high rate for 10–20s.
4) **Timing/DoS**
   - Hold connection open and send slowloris-style single bytes with delays.
   - Parallel connections (if allowed) to see if adapter drops or panics.
5) **Monitor and capture**
   - Run btmon during fuzz: `btmon -i hci0 -w /home/nigel/autopro/bt-fuzz.pcapng >/home/nigel/autopro/bt-fuzz.log 2>&1 &`.
   - Log fuzz script output to `/home/nigel/autopro/rfcomm-fuzz.log`.
   - Watch `dmesg -w` and note any disconnects/resets.

## Success/Stop Criteria
- Success: reproducible crash/reset/disconnect, unexpected banner, or malformed input causes noticeable behavior change.
- Stop if: adapter stops enumerating over USB/BT (requires power cycle) or system logs show severe errors.

## Execution Steps (one run)
1) Start monitoring (separate shell): `dmesg -w`.
2) Start btmon capture: `btmon -i hci0 -w /home/nigel/autopro/bt-fuzz.pcapng >/home/nigel/autopro/bt-fuzz.log 2>&1 &`.
3) Run fuzz script (to be authored) from `/home/nigel/autopro`, targeting MAC 14:85:54:03:1F:B7; write logs to `rfcomm-fuzz.log`.
4) After fuzz, stop btmon: `pkill btmon`; record file sizes and timestamps.
5) If any anomaly, re-run minimal repro on the offending channel and log results.

## Notes
- We have no cleartext visibility into phone-adapter traffic unless Kali is the client; fuzzing is direct RFCOMM interaction from Kali.
- GATT is absent; only RFCOMM/L2CAP surfaces are in scope.
- Keep runs short to avoid filling /home/nigel/autopro; rotate old captures if needed.
