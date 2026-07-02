# ly2601 `index.cgi` Actions (HTTP API)

Base URL: `http://192.168.1.101/cgi-bin/index.cgi`

## GET `id=host`
- Returns device state (appver, sn, wifi MAC, etc.). Response is malformed JSON if numeric fields are unset (`"mic": , "vid": , "aud": , "delay": , "sig":`); set them via `id=set` first to get parseable JSON.

## Setters (`id=set&...`)
- `mic=<0..>`: mic/mouse mode index.
- `vid=<0..>`: video mode index.
- `aud=<0..>`: audio mode index.
- `delay=<0..>`: delay index.
- `wifi=<6|36|149>`: AP channel selection.
- `conn=aoa|adb`: connection mode.
- `func=carplay|hicar`: feature selection.
- `model=<key>`: model key (e.g., `NA`, `ford20` from `res.model` map).
- `icon=<key>`: icon key (e.g., `home` or other values in `res.icon`).
- `rst=1`: factory reset (restore settings).

Example to normalize empty fields:
```
curl -s 'http://192.168.1.101/cgi-bin/index.cgi?id=set&mic=0&vid=0&aud=0&delay=0&sig=36&conn=aoa'
```
Then fetch:
```
curl -s 'http://192.168.1.101/cgi-bin/index.cgi?id=host'
```

## Other endpoints
- `id=p2p`: toggles P2P (UI labels “Switch P2P”).
- `id=logcat`: captures logs.
- `id=upload`: firmware upload (SWUpdate bundle).
- `id=sts`: retrieves STS credentials for OSS firmware fetch.
