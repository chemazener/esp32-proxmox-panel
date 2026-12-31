**English** | [Español](README.es.md)

# esp32-proxmox-panel

A **desk touch panel for a Proxmox VE host**: an ESP32 with a 4" touch screen that shows how the server
is doing, second by second, and lets you start, stop and iGPU-switch its VMs and LXC containers.

<p align="center">
  <img src="docs/stats-dashboard.png" alt="Stats screen: CPU, GPU, memory, disk, network and top machines" width="250">
  &nbsp;&nbsp;
  <img src="docs/stand-front.jpg" alt="3D view of the panel in its desk stand" width="375">
</p>
<p align="center"><sub>Left: real screen capture · Right: 3D view of the printable desk stand</sub></p>

```mermaid
flowchart LR
  P["ESP32 panel<br>touch UI over WiFi"] -->|"HTTP + X-API-Key"| A["vm-switcher-api<br>FastAPI, port 8088"]
  A -->|"/proc, /sys, nvidia-smi"| H["Proxmox VE host"]
  A -->|"qm / pct"| M["VMs and containers"]
```

The panel is a thin client. The API runs **on the Proxmox host itself**, reads its sensors and runs `qm` / `pct`.

## Features

- **Stats screen (default view), refreshed every second**, with 150-second graphs:
  - CPU: total and per-thread load, temperature, watts, GHz, voltage, load average, tasks and fans.
  - NVIDIA GPU: load, temperature, watts, VRAM, clock and fan.
  - RAM, ZFS cache and swap; disk space, temperature and throughput; network traffic.
  - The three machines using the most CPU.
- **Machine selector**: tap the screen to list every VM and CT, then start or stop it (graceful shutdown).
  It returns to the stats after 30 s, or when you tap the header.
- **iGPU-group switch**: a long press on a GPU-passthrough VM shuts down the active one and boots the target.
- **Fast and light**: measurements are taken in the background, only while a panel is asking for them.
- **Rotatable image**: flip picture and touch 180° over WiFi, so the USB port can sit at the top or the bottom.
- **OTA firmware updates** over WiFi after the first USB flash.
- **Auto screen-off** together with the host's monitor. See [below](#auto-screen-off-on-host-inactivity).
- **Printable desk stand** with a hidden cable.

The on-screen text is in Spanish.

## Repository layout

| Folder | What |
|---|---|
| `firmware/` | PlatformIO project for the ESP32 (TFT_eSPI). Copy `secrets.example.h` to `secrets.h`. |
| `firmware/tools/` | `girar.py` flips the image; `captura.py` saves a screenshot of the panel (needs Pillow). |
| `backend/` | `vm-switcher-api`, a FastAPI service (`/stats`, `/machines`, `/start`, `/stop`, `/switch`, `/occupancy`, `/gpu`…). |
| `case/` | Desk stand: three STL files and the parametric OpenSCAD source. |
| `monitor-idle.py` | Optional host helper that blanks the host monitor **and** this panel on inactivity. |

## Hardware

- **LCDWIKI E32R40T**: an ESP32-WROOM-32E with a 4" **320×480 ST7796** resistive touch display and USB-C.
- A **Proxmox VE** host. ZFS and an NVIDIA card are optional: without them those blocks show no data.
  Sensors have been tested on one Intel host; missing ones read 0.

## Backend setup

On the Proxmox host, as root:

```bash
mkdir -p /opt/vm-switcher-api && cp backend/*.py backend/requirements.txt /opt/vm-switcher-api/
cp backend/.env.example /opt/vm-switcher-api/.env          # then set API_TOKEN
cd /opt/vm-switcher-api
apt install -y python3-venv
python3 -m venv venv && ./venv/bin/pip install -r requirements.txt
```

Then install `backend/vm-switcher-api.service.example` as `/etc/systemd/system/vm-switcher-api.service`
and run `systemctl enable --now vm-switcher-api`.

The network card, disk and ZFS pool are detected automatically; override them with `STATS_NIC`,
`STATS_DISK` and `STATS_ZPOOL` in `.env`.

## Firmware setup

```bash
cd firmware
cp include/secrets.example.h include/secrets.h   # then edit secrets.h
pio run -t upload                                # first flash over USB
```

Set your WiFi, `API_HOST` / `API_PORT`, the same `API_TOKEN` as the backend and, if you like, `GPU_NAME`.
Later updates can go over WiFi: `pio run -t upload --upload-port <panel-ip>`.

To put the USB port at the bottom, as the desk stand needs:

```bash
./tools/girar.py <panel-ip> abajo    # "arriba" = USB at the top (default)
```

## Auto screen-off on host inactivity

Optional. The panel can sleep together with the host's monitor: when there is no keyboard/mouse
activity for `MONITOR_IDLE_S` seconds the backlight turns off, and it wakes on the next activity
(or on a local touch — the first tap on a dark screen only wakes it, it doesn't trigger an action).

How it works:

1. **`monitor-idle.py`** runs on the Proxmox host (`monitor-idle.service.example`). It watches
   keyboard/mouse activity and writes `/run/monitor-idle.state` (`0` = active, `1` = idle), also
   blanking the host's own framebuffer.
2. The **backend** reports that flag as `host.idle` in `/stats`.
3. The **firmware** reads `host.idle` and drives the `TFT_BL` backlight accordingly.

Detecting activity **through USB passthrough**: if your keyboard/mouse receiver is passed through to a
VM (so the host no longer sees it via `evdev`), `monitor-idle.py` also watches the device at the URB
level with **`usbmon`** (`/sys/kernel/debug/usb/usbmon`), so activity inside the VM still counts. Set
the receiver's USB id with `MONITOR_HID_USB` (default `046d:c52e`, a Logitech unifying receiver) and
make sure the `usbmon` module is loaded (`echo usbmon > /etc/modules-load.d/usbmon.conf`).

```bash
sudo cp monitor-idle.py /usr/local/bin/monitor-idle.py
sudo cp monitor-idle.service.example /etc/systemd/system/monitor-idle.service   # edit envs first
sudo apt install python3-evdev && echo usbmon | sudo tee /etc/modules-load.d/usbmon.conf
sudo systemctl enable --now monitor-idle.service
```

> Note: the host can't read the real DPMS state of a monitor driven by a passthrough GPU, so screen-off
> is approximated by "no input for `MONITOR_IDLE_S`". Set that to match your monitor's sleep timeout.

## Desk stand

<img src="docs/stand-back.jpg" alt="Back view, cable leaving through the rear slot" width="380"> <img src="docs/stand-exploded.jpg" alt="Exploded view" width="380">

Portrait, tilted 12°, with the USB plug hidden inside the base. Three parts, no print supports, four M3×10
screws. See [`case/`](case/). It replaces the earlier flat case, which had two faults: the bezel lip hit the
PCB, and the screw posts were missing from the tray.

## Security notes

- `API_TOKEN` is a shared secret over plain HTTP. Keep the API on a trusted LAN or VPN, never on the
  internet: it can start and stop your VMs, and it runs as root on the host.
- `secrets.h` and `.env` are gitignored; only the `.example` templates are committed.
- Set `OTA_PASSWORD`, or anyone on your WiFi can reflash the panel.

## Also available as

An earlier version was contributed to the **ESP32 Cheap Yellow Display** community:
[witnessmenow/ESP32-Cheap-Yellow-Display#398](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/pull/398).

Built with [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI) and [FastAPI](https://fastapi.tiangolo.com/).

---
By [@chemazener](https://github.com/chemazener) · [LoMásTrend.com](https://lomastrend.com/proyectos/panel-proxmox-esp32.html)
