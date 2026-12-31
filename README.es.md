[English](README.md) | **Español**

# esp32-proxmox-panel

Un **panel táctil de sobremesa para un servidor Proxmox VE**: un ESP32 con pantalla de 4" que enseña cómo va
el servidor, segundo a segundo, y permite encender, apagar y conmutar sus máquinas virtuales y contenedores.

<p align="center">
  <img src="docs/stats-dashboard.png" alt="Pantalla de estadísticas: procesador, gráfica, memoria, disco, red y máquinas" width="250">
  &nbsp;&nbsp;
  <img src="docs/stand-front.jpg" alt="Vista 3D del panel en su soporte de sobremesa" width="375">
</p>
<p align="center"><sub>Izquierda: captura real · Derecha: vista 3D del soporte para imprimir</sub></p>

```mermaid
flowchart LR
  P["Panel ESP32<br>táctil, por WiFi"] -->|"HTTP + X-API-Key"| A["vm-switcher-api<br>FastAPI, puerto 8088"]
  A -->|"/proc, /sys, nvidia-smi"| H["Servidor Proxmox VE"]
  A -->|"qm / pct"| M["Máquinas y contenedores"]
```

El panel es un cliente ligero. La API funciona **en el propio servidor Proxmox**: lee sus sensores y ejecuta `qm` / `pct`.

## Características

- **Estadísticas cada segundo** en la pantalla principal, con gráficas de 150 segundos:
  - Procesador: uso total y por hilo, temperatura, vatios, GHz, voltaje, carga, tareas y ventiladores.
  - Gráfica NVIDIA: uso, temperatura, vatios, memoria de vídeo, frecuencia y ventilador.
  - RAM, caché de ZFS e intercambio; espacio, temperatura y velocidad del disco; tráfico de red.
  - Las tres máquinas que más procesador gastan.
- **Selector de máquinas**: con un toque aparece la lista para encenderlas o apagarlas de forma ordenada.
  Vuelve a las estadísticas a los 30 s o al tocar la cabecera.
- **Conmutación de grupo iGPU**: un toque prolongado apaga la máquina que tiene la gráfica y arranca la elegida.
- **Rápido y ligero**: las medidas se toman en segundo plano, y solo mientras algún panel las pide.
- **Imagen girable** 180° por WiFi, con el táctil incluido, para dejar el USB arriba o abajo.
- **Actualización por WiFi (OTA)** tras la primera grabación por USB.
- **Apagado automático** a la vez que el monitor del servidor. Ver [más abajo](#apagado-automático-por-inactividad).
- **Soporte de sobremesa** para imprimir, con el cable oculto.

## Contenido

| Carpeta | Qué hay |
|---|---|
| `firmware/` | Proyecto PlatformIO del ESP32 (TFT_eSPI). Copia `secrets.example.h` a `secrets.h`. |
| `firmware/tools/` | `girar.py` gira la imagen; `captura.py` guarda una captura del panel (necesita Pillow). |
| `backend/` | `vm-switcher-api`, un servicio FastAPI (`/stats`, `/machines`, `/start`, `/stop`, `/switch`, `/occupancy`, `/gpu`…). |
| `case/` | Soporte de sobremesa: tres STL y el modelo paramétrico de OpenSCAD. |
| `monitor-idle.py` | Ayudante opcional que apaga el monitor del servidor **y** este panel cuando no hay actividad. |

## Material

- **LCDWIKI E32R40T**: un ESP32-WROOM-32E con pantalla táctil resistiva de 4" (**320×480, ST7796**) y USB-C.
- Un servidor **Proxmox VE**. ZFS y la gráfica NVIDIA son opcionales: sin ellos, esos bloques salen sin datos.
  Los sensores están probados en un solo equipo Intel; los que falten marcan 0.

## Instalar la API

En el servidor Proxmox, como root:

```bash
mkdir -p /opt/vm-switcher-api && cp backend/*.py backend/requirements.txt /opt/vm-switcher-api/
cp backend/.env.example /opt/vm-switcher-api/.env          # y pon tu API_TOKEN
cd /opt/vm-switcher-api
apt install -y python3-venv
python3 -m venv venv && ./venv/bin/pip install -r requirements.txt
```

Después instala `backend/vm-switcher-api.service.example` como `/etc/systemd/system/vm-switcher-api.service`
y ejecuta `systemctl enable --now vm-switcher-api`.

La tarjeta de red, el disco y el pool de ZFS se detectan solos; se pueden fijar con `STATS_NIC`,
`STATS_DISK` y `STATS_ZPOOL` en `.env`.

## Grabar el firmware

```bash
cd firmware
cp include/secrets.example.h include/secrets.h   # y edítalo
pio run -t upload                                # la primera vez, por USB
```

Pon tu WiFi, `API_HOST` / `API_PORT`, el mismo `API_TOKEN` que en la API y, si quieres, `GPU_NAME`.
Las siguientes veces puede ir por WiFi: `pio run -t upload --upload-port <ip-del-panel>`.

Para dejar el USB abajo, como pide el soporte de sobremesa:

```bash
./tools/girar.py <ip-del-panel> abajo    # «arriba» = USB arriba (de fábrica)
```

## Apagado automático por inactividad

Opcional. `monitor-idle.py` funciona en el servidor y vigila el teclado y el ratón. Tras `MONITOR_IDLE_S`
segundos sin actividad escribe `1` en `/run/monitor-idle.state`; la API lo envía en `/stats` y el panel apaga
su pantalla. Se enciende al volver la actividad o al tocarla (ese primer toque solo la enciende).

Si el receptor USB está cedido a una máquina virtual, la actividad se detecta con `usbmon`; indica su
identificador en `MONITOR_HID_USB`.

```bash
sudo cp monitor-idle.py /usr/local/bin/monitor-idle.py
sudo cp monitor-idle.service.example /etc/systemd/system/monitor-idle.service   # edita antes las variables
sudo apt install python3-evdev && echo usbmon | sudo tee /etc/modules-load.d/usbmon.conf
sudo systemctl enable --now monitor-idle.service
```

## Soporte de sobremesa

<img src="docs/stand-back.jpg" alt="Vista trasera, con el cable por la ranura" width="380"> <img src="docs/stand-exploded.jpg" alt="Despiece" width="380">

En vertical, reclinado 12° y con el conector USB oculto en la peana. Tres piezas, sin soportes de impresión y
con cuatro tornillos M3×10. Ver [`case/`](case/README.es.md). Sustituye a la carcasa plana anterior, que tenía
dos fallos: el labio del marco chocaba con la placa y a la bandeja le faltaban los pilares de los tornillos.

## Seguridad

- `API_TOKEN` es una clave compartida que viaja por HTTP sin cifrar. Deja la API en una red de confianza o una
  VPN, nunca en internet: puede encender y apagar tus máquinas y funciona como root en el servidor.
- `secrets.h` y `.env` están excluidos de git; solo se suben las plantillas `.example`.
- Pon `OTA_PASSWORD`; si no, cualquiera en tu WiFi puede regrabar el panel.

## También en

Una versión anterior se aportó a la comunidad **ESP32 Cheap Yellow Display**:
[witnessmenow/ESP32-Cheap-Yellow-Display#398](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/pull/398).

---
Por [@chemazener](https://github.com/chemazener) · Desarrollado por [LoMásTrend.com](https://lomastrend.com/proyectos/panel-proxmox-esp32.html)
