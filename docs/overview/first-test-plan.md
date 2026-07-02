# Wireless CarPlay Adapter - First Test Plan

## Constraints
- Do not touch existing wired ethernet settings (used for SSH). Only configure new USB gadget interfaces, built-in Wi-Fi, and the Alfa WiFi+BT dongle.
- No destructive actions.

## Objectives
- Enumerate USB exposure (RNDIS/ECM, CDC ACM console, storage).
- Capture passive RF (Bluetooth adverts, Wi-Fi AP beacons) during power-up.
- Collect initial traffic/evidence without altering device state beyond interface bring-up on non-eth links.

## Prep
- Attach Alfa WiFi+BT dongle; keep eth interface untouched.
- Start baseline logging: `sudo dmesg -w`.
- Enable USB capture: `sudo modprobe usbmon; sudo tcpdump -i usbmon0 -w /tmp/usbmon-carplay.pcap -s0 -vv`.

## Steps
1) Plug adapter via USB directly (no Cynthion). Run `lsusb -v`, `usb-devices`, inspect `/sys/bus/usb/devices/*/{product,manufacturer}`.
2) Check new interfaces: `ip link`, `ip addr`, `ls /sys/class/net`. If net iface (usb0/enx*), sniff only that iface: `sudo tcpdump -i <iface> -w /tmp/usbnet.pcap -s0 -vv`.
3) If USB net iface is silent, attempt DHCP on that iface only; if no lease, set link-local 169.254.x.y or common vendor default (e.g., 192.168.50.2/24) on that iface and probe (ARP/ping/gw). Do not modify eth.
4) Serial/console: `ls /dev/ttyACM* /dev/ttyUSB* 2>/dev/null`; if present, `stty -F /dev/ttyACM0 -a`; attach `screen /dev/ttyACM0 115200` and log output.
5) Storage: `lsblk -f`; if block device appears, mount read-only: `sudo mount -o ro /dev/sdX1 /mnt/adapter`; copy contents to evidence dir; compute sha256.
6) Passive RF (Alfa):
   - Bluetooth: `sudo btmon -w /tmp/bt-carplay.pcapng` and `sudo btmgmt find`.
- Wi-Fi: `iw dev` to pick Alfa iface; `sudo ip link set <wlan> down; sudo iw <wlan> set monitor control; sudo ip link set <wlan> up; sudo airodump-ng -w /tmp/wifi-carplay --band abg <wlan>` to catch 5 GHz AP/SSID/channel.
7) Correlate: map MAC OUIs across USB net iface and RF beacons; note SSID/channel, BT name/class, IP ranges, services (run nmap limited scan on USB iface only if reachable).
8) Stop captures, hash pcaps/logs, record paths for reporting.

## Notes
- Leave wired eth untouched throughout.
- Keep Cynthion out of path until post-baseline USB behavior is understood.
- Rooted Android not required yet; keep available for later bridging tests.
