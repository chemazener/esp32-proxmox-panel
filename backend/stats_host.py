"""Estadisticas del host Proxmox cada segundo, para el panel ESP32 (GET /stats).

Opcional en .env: STATS_NIC, STATS_DISK, STATS_ZPOOL (si faltan, se detectan).

Todo sale de /proc y /sys (barato); solo nvidia-smi (~30 ms) y zpool (cada 15 s) lanzan procesos.
El hilo SOLO mide mientras alguien pregunta: si nadie pide /stats en 15 s, se queda dormido.
"""
import glob
import os
import subprocess
import threading
import time



def _detecta_nic():
    """Primera tarjeta fisica conectada al puente vmbr0; si no hay, la primera fisica."""
    fis = [d.split("/")[-2] for d in sorted(glob.glob("/sys/class/net/*/device"))]
    return next((n for n in fis if os.path.exists(f"/sys/class/net/vmbr0/brif/{n}")), fis[0] if fis else "")


def _detecta_disco():
    d = [os.path.basename(x) for x in sorted(glob.glob("/sys/block/nvme*n1")) + sorted(glob.glob("/sys/block/sd?"))]
    return d[0] if d else ""


NIC = os.environ.get("STATS_NIC") or _detecta_nic()
DISCO = os.environ.get("STATS_DISK") or _detecta_disco()
ZPOOL = os.environ.get("STATS_ZPOOL") or "rpool"
_ev = threading.Event()
_nuevo = threading.Condition()
_datos: dict = {}
_pedido = 0.0
_hilo = None
_arranque = threading.Lock()


def _txt(p, d=""):
    try:
        with open(p) as f:
            return f.read().strip()
    except OSError:
        return d


def _num(p, d=0):
    try:
        return int(_txt(p))
    except ValueError:
        return d


def _hwmon(nombre):
    for d in glob.glob("/sys/class/hwmon/hwmon*"):
        if _txt(d + "/name").startswith(nombre):
            return d
    return ""


def _cpu():
    out = []
    for l in _txt("/proc/stat").splitlines():
        if not l.startswith("cpu"):
            break
        v = [int(x) for x in l.split()[1:9]]
        out.append((sum(v), v[3] + v[4]))
    return out


def _disco():
    for l in _txt("/proc/diskstats").splitlines():
        p = l.split()
        if p[2] == DISCO:
            return int(p[5]) * 512, int(p[9]) * 512, int(p[3]) + int(p[7]), int(p[12])
    return 0, 0, 0, 0


def _red():
    b = f"/sys/class/net/{NIC}/statistics/"
    return _num(b + "rx_bytes"), _num(b + "tx_bytes")


def _cgs():
    """{vmid: (cpu_usec, ram_bytes)} de cada CT/VM encendida, leido de sus cgroups."""
    out = {}
    for d in glob.glob("/sys/fs/cgroup/lxc/[0-9]*") + glob.glob("/sys/fs/cgroup/qemu.slice/[0-9]*.scope"):
        i = os.path.basename(d).split(".")[0]
        if not i.isdigit():
            continue
        for l in _txt(d + "/cpu.stat").splitlines():
            if l.startswith("usage_usec"):
                out[int(i)] = (int(l.split()[1]), _num(d + "/memory.current"))
                break
    return out


def _gpu():
    try:
        r = subprocess.run(["nvidia-smi", "--query-gpu=utilization.gpu,memory.used,memory.total,temperature.gpu,"
                            "power.draw,power.limit,fan.speed,clocks.gr,clocks.mem", "--format=csv,noheader,nounits"],
                           capture_output=True, text=True, timeout=3)
        v = [float(x) if x.strip().replace(".", "", 1).isdigit() else 0.0 for x in r.stdout.splitlines()[0].split(",")]
        k = ("uso", "vram", "vram_t", "temp", "w", "w_max", "vent", "mhz", "mhz_mem")
        return {a: int(round(b)) for a, b in zip(k, v)} | {"ok": True}
    except Exception:
        return {"ok": False}


def _zfs():
    try:
        r = subprocess.run(["zpool", "list", "-Hp", "-o", "alloc,size,health", ZPOOL],
                           capture_output=True, text=True, timeout=5).stdout.split()
        return int(r[0]) // 2**30, int(r[1]) // 2**30, r[2]
    except Exception:
        return 0, 0, "?"


def _bucle(nombres):
    global _datos
    core, nct = _hwmon("coretemp") or _hwmon("k10temp"), _hwmon("nct67")
    nvme, pch = _hwmon("nvme"), _hwmon("pch")
    rapl = "/sys/class/powercap/intel-rapl:0/energy_uj"
    rapl_max = _num("/sys/class/powercap/intel-rapl:0/max_energy_range_uj", 1)
    freqs = glob.glob("/sys/devices/system/cpu/cpu[0-9]*/cpufreq/scaling_cur_freq")
    ant, zfs, zt = None, (0, 0, "?"), 0.0
    sig = time.monotonic()
    while True:
        if time.monotonic() - _pedido > 15:
            _ev.clear()
            _ev.wait()
            ant, sig = None, time.monotonic()
        try:
            t = time.monotonic()
            act = (t, _cpu(), _disco(), _red(), _num(rapl), _cgs())
            if ant is None:
                ant = act
                time.sleep(0.4)
                t = time.monotonic()
                act = (t, _cpu(), _disco(), _red(), _num(rapl), _cgs())
            dt = max(0.05, act[0] - ant[0])
            uso = [max(0, min(100, round(100 * (1 - (b[1] - a[1]) / max(1, b[0] - a[0])))))
                   for a, b in zip(ant[1], act[1])]
            mem = {l.split(":")[0]: int(l.split()[1]) for l in _txt("/proc/meminfo").splitlines()}
            arc = 0
            for l in _txt("/proc/spl/kstat/zfs/arcstats").splitlines():
                if l.startswith("size "):
                    arc = int(l.split()[2])
            if t - zt > 15:
                zfs, zt = _zfs(), t
            la = _txt("/proc/loadavg").split()
            f = [_num(x) for x in freqs] or [0]
            d0, d1 = ant[2], act[2]
            nom = nombres()
            top = sorted(({"id": i, "n": nom.get(i, "")[:14],
                           "cpu": round((c - ant[5][i][0]) / dt / 1e4),      # 100 = un nucleo entero
                           "ram": m // 2**20} for i, (c, m) in act[5].items() if i in ant[5]),
                         key=lambda x: -x["cpu"])
            datos = {
                "host": os.uname().nodename, "hora": time.strftime("%H:%M:%S"),
                "uptime": int(float(_txt("/proc/uptime", "0").split()[0])),
                "idle": _txt("/run/monitor-idle.state") == "1",
                "cpu": {"uso": uso[0], "hilos": uso[1:], "temp": _num(core + "/temp1_input") // 1000,
                        "mhz": max(f) // 1000, "w": round(((act[4] - ant[4]) % rapl_max) / 1e6 / dt),
                        "carga": [float(x) for x in la[:3]], "tareas": int(la[3].split("/")[1]),
                        "mv": _num(nct + "/in0_input"),
                        "vent": [_num(nct + "/fan1_input"), _num(nct + "/fan2_input")]},
                "gpu": _gpu(),
                "ram": {"mb": (mem["MemTotal"] - mem["MemAvailable"]) // 1024, "t": mem["MemTotal"] // 1024,
                        "arc": arc // 2**20, "swap": (mem["SwapTotal"] - mem["SwapFree"]) // 1024,
                        "swap_t": mem["SwapTotal"] // 1024},
                "disco": {"gb": zfs[0], "t": zfs[1], "salud": zfs[2], "temp": _num(nvme + "/temp1_input") // 1000,
                          "lee": round((d1[0] - d0[0]) / dt / 1024), "esc": round((d1[1] - d0[1]) / dt / 1024),
                          "iops": round((d1[2] - d0[2]) / dt), "ocup": min(100, round((d1[3] - d0[3]) / dt / 10))},
                "red": {"baja": round((act[3][0] - ant[3][0]) / dt / 1024),
                        "sube": round((act[3][1] - ant[3][1]) / dt / 1024)},
                "chipset": _num(pch + "/temp1_input") // 1000,
                "maq": {"n": len(act[5]), "top": top[:3]},
            }
            ant = act
            with _nuevo:
                _datos = datos
                _nuevo.notify_all()
        except Exception as e:
            print("stats_host:", repr(e), flush=True)
        sig = max(sig + 1.0, time.monotonic() + 0.1)
        time.sleep(max(0.0, sig - time.monotonic()))


def leer(nombres):
    """Ultima medida. La primera vez (o tras dormir) espera a que haya una reciente."""
    global _pedido, _hilo, _datos
    dormido = time.monotonic() - _pedido > 15
    _pedido = time.monotonic()
    with _arranque:
        if _hilo is None:
            _hilo = threading.Thread(target=_bucle, args=(nombres,), daemon=True, name="stats-host")
            _hilo.start()
    _ev.set()
    with _nuevo:
        if dormido:
            _datos = {}
        if not _datos:
            _nuevo.wait(timeout=2.5)
        return _datos
