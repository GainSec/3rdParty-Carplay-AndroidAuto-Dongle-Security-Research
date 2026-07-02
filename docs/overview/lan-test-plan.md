# LAN Test Plan — Wireless CarPlay Adapter (MAYTON_Pro2-3C48)

## Context
- Connected via Wi-Fi on `wlan0` (mt7921u) to SSID `MAYTON_Pro2-3C48`, PSK `88888888`.
- Current IP: 192.168.1.102/24 (verify before tests).
- Goal: discover services, HTTP/UIs, update endpoints, and control surfaces over LAN.

## Constraints
- Leave eth0 untouched.
- No destructive actions; read-only probes first.
- Keep captures/logs under `/home/nigel/autopro`.

## Baseline Info
- Confirm IP/GW: `ip addr show wlan0`, `ip route show`, `arp -an`.
- Identify gateway (likely adapter): ping broadcast/gateway to find live host.

## Recon Steps
1) **Host discovery**
   - `arp -an` to see peers on 192.168.1.0/24.
   - `nmap -sn 192.168.1.0/24 -oN /home/nigel/autopro/lan-ping-sweep.txt`.
2) **Port scan (adapter IP)**
   - Identify adapter IP (likely default GW or ARP entry).
   - `nmap -sV -sC -Pn -p- <adapter_ip> -oN /home/nigel/autopro/lan-fullscan.txt` (if time, else top-ports).
   - Quick top ports: `nmap -sV -sC -Pn --top-ports 200 <adapter_ip> -oN /home/nigel/autopro/lan-topports.txt`.
3) **Web/HTTP/HTTPS**
   - If ports 80/443/8080/etc open: `whatweb <adapter_ip>:<port>`; curl headers: `curl -i http://<ip>:<port>/`.
   - Mirror HTTP UI if small: `wget -r -np -k http://<ip>:<port>/` into `/home/nigel/autopro/http-dump`.
4) **mDNS/SSDP/UPnP/DNS-SD**
   - `avahi-browse -art > /home/nigel/autopro/mdns.txt`.
   - `nmap -sU -p 1900 --script=ssdp-discover <adapter_ip> -oN /home/nigel/autopro/ssdp.txt`.
5) **API fuzz/light probes**
   - If HTTP API discovered, enumerate endpoints (dirsearch/ffuf with small wordlist) saved to `/home/nigel/autopro/http-enum.txt`.
6) **Firmware/update check**
   - Look for update endpoints/URLs in HTTP responses or JS; save findings to `findings` log.
7) **Service-specific**
   - If SSH/Telnet: banner grab only (`nc <ip> <port>`).
   - If SMB/FTP/TFTP: list shares/dir read if allowed.
8) **Capture**
   - Passive packet capture during tests: `tcpdump -i wlan0 -w /home/nigel/autopro/lan-test.pcap -s0` (stop after recon).

## Evidence/Logging
- Save all scan outputs in `/home/nigel/autopro/`.
- Note adapter IP, open ports, service banners, any creds/config exposed.

## Success Criteria
- Identify IP, open ports/services, presence of web/UI/API, potential update endpoints.
- Collect packet capture and mDNS/SSDP info for offline review.

## Next Actions After Recon
- Deep dive on any HTTP/API (auth, endpoints).
- Check for default creds or hidden endpoints.
- Consider MITM of firmware/update if applicable.
