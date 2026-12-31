// Pantalla principal: todas las medidas del host Proxmox, cada segundo (GET /stats).
//
// Cada bloque se dibuja entero en un sprite y se vuelca de golpe: así no parpadea. El sprite es uno
// solo, de 72 líneas como mucho (46 KB), porque esta placa no tiene PSRAM.
// Sin acentos en los textos: las fuentes de TFT_eSPI solo llevan ASCII (por eso «CT/VM», «vent.»).
#pragma once
#include <WebServer.h>

#define ST_H_MAX 72
#define ST_HIST  150      // segundos de historia de las gráficas (1 punto = 1 s)

TFT_eSprite spr = TFT_eSprite(&tft);
WebServer   webCaptura(80);
static WiFiClient* capturaA = nullptr;    // si apunta a un cliente, los bloques van a él y no a la pantalla

struct Stats {
    bool ok;
    unsigned long ms;                     // millis() de la última medida buena
    char host[16], hora[10];
    uint32_t uptime;
    int  cpu, nh, hilo[16], cTemp, mhz, cW, tareas, mv, v1, v2, chip;
    float l1, l5, l15;
    bool gOk;
    int  gpu, vram, vramT, gTemp, gW, gWmax, gVent, gMhz;
    int  ram, ramT, arc, swp, swpT;
    int  dGb, dT, dTemp, lee, esc, iops, ocup; bool dBien;
    int  baja, sube;
    int  nMaq, nTop;
    struct { int id, cpu, ram; char n[16]; } top[3];
} st;

static int16_t hCpu[ST_HIST], hGpu[ST_HIST];
static int32_t hBaja[ST_HIST], hSube[ST_HIST];

#define C_FONDO  tft.color565(8, 11, 18)
#define C_CAJA   tft.color565(20, 25, 35)
#define C_HUECO  tft.color565(38, 46, 62)
#define C_GRIS   tft.color565(150, 162, 180)
#define C_CPU    tft.color565(255, 95, 85)
#define C_GPU    tft.color565(255, 215, 0)
#define C_RAM    tft.color565(100, 180, 255)
#define C_DISCO  tft.color565(80, 220, 110)
#define C_RED    tft.color565(200, 130, 255)
#define C_SUBE   tft.color565(255, 160, 70)

bool pollStats() {
    if (WiFi.status() != WL_CONNECTED) return false;
    static HTTPClient http;
    static WiFiClient cli;
    http.setReuse(true);
    http.setConnectTimeout(800);
    http.setTimeout(3000);
    http.begin(cli, apiUrl("/stats"));
    http.addHeader("X-API-Key", API_TOKEN);
    int code = http.GET();
    if (code != 200) { http.end(); return false; }
    String body = http.getString();
    http.end();
    JsonDocument d;
    if (deserializeJson(d, body)) return false;

    strlcpy(st.host, d["host"] | "", sizeof(st.host));
    strlcpy(st.hora, d["hora"] | "", sizeof(st.hora));
    st.uptime = d["uptime"] | 0;
    hostIdle  = d["idle"] | false;
    JsonObject c = d["cpu"];
    st.cpu = c["uso"] | 0;  st.cTemp = c["temp"] | 0;  st.mhz = c["mhz"] | 0;  st.cW = c["w"] | 0;
    st.tareas = c["tareas"] | 0;  st.mv = c["mv"] | 0;
    st.l1 = c["carga"][0] | 0.0f;  st.l5 = c["carga"][1] | 0.0f;  st.l15 = c["carga"][2] | 0.0f;
    st.v1 = c["vent"][0] | 0;  st.v2 = c["vent"][1] | 0;
    st.nh = 0;
    for (JsonVariant v : c["hilos"].as<JsonArray>()) if (st.nh < 16) st.hilo[st.nh++] = v.as<int>();
    st.chip = d["chipset"] | 0;
    JsonObject g = d["gpu"];
    st.gOk = g["ok"] | false;
    st.gpu = g["uso"] | 0;  st.vram = g["vram"] | 0;  st.vramT = g["vram_t"] | 0;  st.gTemp = g["temp"] | 0;
    st.gW = g["w"] | 0;  st.gWmax = g["w_max"] | 0;  st.gVent = g["vent"] | 0;  st.gMhz = g["mhz"] | 0;
    JsonObject r = d["ram"];
    st.ram = r["mb"] | 0;  st.ramT = r["t"] | 0;  st.arc = r["arc"] | 0;  st.swp = r["swap"] | 0;  st.swpT = r["swap_t"] | 0;
    JsonObject k = d["disco"];
    st.dGb = k["gb"] | 0;  st.dT = k["t"] | 0;  st.dTemp = k["temp"] | 0;  st.lee = k["lee"] | 0;
    st.esc = k["esc"] | 0;  st.iops = k["iops"] | 0;  st.ocup = k["ocup"] | 0;
    st.dBien = strcmp(k["salud"] | "", "ONLINE") == 0;
    st.baja = d["red"]["baja"] | 0;  st.sube = d["red"]["sube"] | 0;
    st.nMaq = d["maq"]["n"] | 0;
    st.nTop = 0;
    for (JsonObject m : d["maq"]["top"].as<JsonArray>()) {
        if (st.nTop >= 3) break;
        auto& t = st.top[st.nTop++];
        t.id = m["id"] | 0;  t.cpu = m["cpu"] | 0;  t.ram = m["ram"] | 0;
        strlcpy(t.n, m["n"] | "", sizeof(t.n));
    }
    memmove(hCpu,  hCpu + 1,  sizeof(hCpu)  - sizeof(hCpu[0]));   hCpu[ST_HIST - 1]  = st.cpu;
    memmove(hGpu,  hGpu + 1,  sizeof(hGpu)  - sizeof(hGpu[0]));   hGpu[ST_HIST - 1]  = st.gpu;
    memmove(hBaja, hBaja + 1, sizeof(hBaja) - sizeof(hBaja[0]));  hBaja[ST_HIST - 1] = st.baja;
    memmove(hSube, hSube + 1, sizeof(hSube) - sizeof(hSube[0]));  hSube[ST_HIST - 1] = st.sube;
    st.ok = true;
    st.ms = millis();
    return true;
}

// ---------- Piezas ----------
static uint16_t colTemp(int t, int aviso, int malo) { return t >= malo ? TFT_RED : t >= aviso ? TFT_ORANGE : TFT_WHITE; }

static String coma(float v, int dec) { String s(v, (unsigned int)dec); s.replace('.', ','); return s; }
static String gb(int mb)  { return coma(mb / 1024.0f, mb < 10240 ? 1 : 0); }
static String vel(int kb) { return kb < 1000 ? String(kb) + " KB/s" : coma(kb / 1024.0f, kb < 102400 ? 1 : 0) + " MB/s"; }

// Texto pequeño (fuente 2, 16 px). Devuelve la x donde acaba.
static int txt(const String& s, int x, int y, uint16_t col, uint8_t datum = TL_DATUM) {
    spr.setTextDatum(datum);
    spr.setTextColor(col);
    int w = spr.drawString(s, x, y, 2);
    return x + w;
}
// Etiqueta gris + valor claro, seguidos
static int dato(const char* et, const String& v, int x, int y, uint16_t col = TFT_WHITE) {
    if (et[0]) x = txt(et, x, y, C_GRIS) + 4;
    return txt(v, x, y, col) + 10;
}
static int grados(int t, int x, int y, uint16_t col) {
    x = txt(String(t), x, y, col);
    spr.drawCircle(x + 3, y + 4, 2, col);
    return txt("C", x + 7, y, col) + 10;
}
static void barra(int x, int y, int w, int h, int pct, uint16_t col) {
    pct = constrain(pct, 0, 100);
    spr.fillRoundRect(x, y, w, h, 3, C_HUECO);
    int fw = w * pct / 100;
    if (fw > 0) spr.fillRoundRect(x, y, max(fw, 6), h, 3, col);
}
static void bloque(int y, int h) {            // vuelca el bloque a la pantalla (o a la captura)
    if (capturaA) {
        const uint8_t* p = (const uint8_t*)spr.getPointer();
        size_t n = (size_t)SCR_W * h * 2, hecho = 0;
        while (hecho < n && capturaA->connected()) {
            size_t e = capturaA->write(p + hecho, min((size_t)1436, n - hecho));
            if (!e) break;
            hecho += e;
        }
    } else {
        spr.pushSprite(0, y, 0, 0, SCR_W, h);
    }
}
static void caja(int h) { spr.fillSprite(C_FONDO); spr.fillRoundRect(3, 1, SCR_W - 6, h - 2, 6, C_CAJA); }

// Cabecera de CPU y GPU: nombre, porcentaje grande, temperatura, vatios y gráfica de 0 a 100
static void cabezaUso(const char* nom, int pct, int temp, int aviso, int malo, const String& w,
                      const int16_t* hist, uint16_t col) {
    txt(nom, 10, 4, col);
    spr.setFreeFont(&FreeSansBold18pt7b);
    spr.setTextDatum(TL_DATUM);
    spr.setTextColor(TFT_WHITE);
    spr.drawString(String(pct) + "%", 9, 22, 1);
    spr.setTextFont(2);
    grados(temp, 104, 6, colTemp(temp, aviso, malo));
    txt(w, 104, 28, TFT_WHITE);
    const int gx = SCR_W - 10 - ST_HIST, gy = 6, gh = 42;
    spr.fillRect(gx, gy, ST_HIST, gh, C_FONDO);
    spr.drawFastHLine(gx, gy + gh / 2, ST_HIST, C_HUECO);
    for (int i = 0; i < ST_HIST; i++) {
        int a = constrain((int)hist[i], 0, 100) * (gh - 1) / 100;
        spr.drawFastVLine(gx + i, gy + gh - 1 - a, a + 1, col);
    }
}

// ---------- Bloques (suman 480 de alto) ----------
void drawStats() {
    if (!spr.created()) { tft.setTextColor(TFT_RED, TFT_BLACK); tft.drawString("Sin memoria para el dibujo", 8, 8, 2); return; }
    if (needsRedraw && !capturaA) { tft.fillScreen(C_FONDO); needsRedraw = false; }
    int y = 0, h, x;

    h = 26;                                                   // --- cabecera
    spr.fillSprite(C_FONDO);
    bool viejo = !st.ok || millis() - st.ms > 4000;
    if (viejo) {
        txt(WiFi.status() == WL_CONNECTED ? "Sin datos del Proxmox" : "Sin WiFi", 8, 5, TFT_RED);
    } else {
        x = txt(String("PROXMOX ") + st.host, 8, 5, TFT_WHITE) + 12;
        uint32_t m = st.uptime / 60;
        dato("activo", m >= 1440 ? String(m / 1440) + " d " + String(m / 60 % 24) + " h"
                                 : String(m / 60) + " h " + String(m % 60) + " min", x, 5);
    }
    txt(st.hora, SCR_W - 8, 5, viejo ? C_GRIS : TFT_WHITE, TR_DATUM);
    bloque(y, h); y += h;

    h = 54;                                                   // --- CPU
    caja(h);
    cabezaUso("CPU", st.cpu, st.cTemp, 75, 85, String(st.cW) + " W", hCpu, C_CPU);
    bloque(y, h); y += h;

    h = 72;                                                   // --- hilos y detalle de CPU
    caja(h);
    if (st.nh > 0) {
        int paso = 300 / st.nh;
        for (int i = 0; i < st.nh; i++) {
            int a = constrain(st.hilo[i], 0, 100) * 26 / 100, bx = 10 + i * paso;
            spr.fillRect(bx, 6, paso - 4, 26, C_HUECO);
            if (a) spr.fillRect(bx, 32 - a, paso - 4, a, C_CPU);
        }
    }
    x = dato("", coma(st.mhz / 1000.0f, 1) + " GHz", 10, 36);
    x = dato("", coma(st.mv / 1000.0f, 2) + " V", x, 36);
    dato("carga", coma(st.l1, 1) + " " + coma(st.l5, 1) + " " + coma(st.l15, 1), x, 36);
    x = dato("vent.", String(st.v1) + "/" + String(st.v2), 10, 53);
    x = dato("tareas", String(st.tareas), x, 53);
    x = txt("placa", x, 53, C_GRIS) + 4;
    grados(st.chip, x, 53, colTemp(st.chip, 80, 95));
    bloque(y, h); y += h;

    h = 54;                                                   // --- GPU
    caja(h);
    if (st.gOk) cabezaUso(GPU_NAME, st.gpu, st.gTemp, 78, 86, String(st.gW) + " W", hGpu, C_GPU);
    else { txt(GPU_NAME, 10, 4, C_GPU); txt("En uso por una VM o apagada", 10, 26, C_GRIS); }
    bloque(y, h); y += h;

    h = 48;                                                   // --- memoria y detalle de GPU
    caja(h);
    x = dato("VRAM", gb(st.vram) + "/" + gb(st.vramT) + " GB", 10, 4);
    barra(x, 7, SCR_W - 10 - x, 10, st.vramT ? (int)(100L * st.vram / st.vramT) : 0, C_GPU);
    x = dato("", String(st.gMhz) + " MHz", 10, 25);
    x = dato("vent.", String(st.gVent) + "%", x, 25);
    dato("tope", String(st.gWmax) + " W", x, 25);
    bloque(y, h); y += h;

    h = 54;                                                   // --- RAM
    caja(h);
    int p = st.ramT ? (int)(100L * st.ram / st.ramT) : 0;
    x = txt("RAM", 10, 3, C_RAM) + 10;
    x = dato("", gb(st.ram) + "/" + gb(st.ramT) + " GB", x, 3);
    x = dato("ZFS", gb(st.arc), x, 3);
    dato("swap", gb(st.swp) + "/" + gb(st.swpT), x, 3);
    barra(10, 25, 250, 18, p, C_RAM);
    txt(String(p) + "%", SCR_W - 10, 26, p >= 90 ? TFT_RED : TFT_WHITE, TR_DATUM);
    bloque(y, h); y += h;

    h = 62;                                                   // --- disco
    caja(h);
    p = st.dT ? (int)(100L * st.dGb / st.dT) : 0;
    x = txt("DISCO", 10, 3, C_DISCO) + 10;
    x = dato("", String(st.dGb) + "/" + String(st.dT) + " GB", x, 3);
    x = grados(st.dTemp, x, 3, colTemp(st.dTemp, 60, 66));
    if (!st.dBien) txt("REVISAR", SCR_W - 10, 3, TFT_RED, TR_DATUM);
    else txt(String(p) + "%", SCR_W - 10, 3, p >= 90 ? TFT_RED : TFT_WHITE, TR_DATUM);
    barra(10, 23, 300, 12, p, C_DISCO);
    x = dato("lee", vel(st.lee), 10, 40);
    x = dato("esc.", vel(st.esc), x, 40);
    dato("uso", String(st.ocup) + "%", x, 40);
    bloque(y, h); y += h;

    h = 50;                                                   // --- red
    caja(h);
    txt("RED", 10, 3, C_RED);
    txt("baja", 42, 3, C_GRIS);  txt(vel(st.baja), 152, 3, C_RED, TR_DATUM);
    txt("sube", 42, 25, C_GRIS); txt(vel(st.sube), 152, 25, C_SUBE, TR_DATUM);
    {
        const int gx = SCR_W - 10 - ST_HIST, gy = 5, gh = 40;
        int32_t mx = 100;                                     // escala automática, mínimo 100 KB/s
        for (int i = 0; i < ST_HIST; i++) mx = max(mx, max(hBaja[i], hSube[i]));
        spr.fillRect(gx, gy, ST_HIST, gh, C_FONDO);
        for (int i = 0; i < ST_HIST; i++) {
            int a = (int64_t)hBaja[i] * (gh - 1) / mx, b = (int64_t)hSube[i] * (gh - 1) / mx;
            spr.drawFastVLine(gx + i, gy + gh - 1 - a, a + 1, C_RED);
            spr.drawPixel(gx + i, gy + gh - 1 - b, C_SUBE);
            if (b > 0) spr.drawPixel(gx + i, gy + gh - b, C_SUBE);
        }
    }
    bloque(y, h); y += h;

    h = 60;                                                   // --- las 3 máquinas que más CPU gastan
    caja(h);
    for (int i = 0; i < st.nTop; i++) {
        int f = 4 + i * 18;
        x = txt(String(st.top[i].id), 10, f, C_GRIS) + 8;
        txt(st.top[i].n, x, f, TFT_WHITE);
        txt(coma(st.top[i].cpu / (float)max(1, st.nh), 1) + "%", 194, f, C_CPU, TR_DATUM);
        txt(gb(st.top[i].ram) + " GB", 254, f, C_RAM, TR_DATUM);
    }
    txt(String(st.nMaq), SCR_W - 10, 4, TFT_WHITE, TR_DATUM);
    txt("CT/VM", SCR_W - 10, 22, C_GRIS, TR_DATUM);
    bloque(y, h);
}

// ---------- Captura: GET /captura con la misma clave que la API → 320×480 RGB565 (big endian) ----------
void setupCaptura() {
    static const char* cab[] = {"X-API-Key"};
    webCaptura.collectHeaders(cab, 1);
    webCaptura.on("/captura", []() {
        if (webCaptura.header("X-API-Key") != API_TOKEN) { webCaptura.send(401, "text/plain", "no"); return; }
        WiFiClient c = webCaptura.client();
        c.printf("HTTP/1.1 200 OK\r\nContent-Type: application/octet-stream\r\nContent-Length: %d\r\n"
                 "X-Memoria: %u/%u\r\nX-Activo: %lu\r\nConnection: close\r\n\r\n",
                 SCR_W * SCR_H * 2, ESP.getFreeHeap(), ESP.getMaxAllocHeap(), millis() / 1000);
        capturaA = &c;
        drawStats();
        capturaA = nullptr;
        c.stop();
    });
    // GET /girar?usb=abajo|arriba — sin parámetro, solo dice cómo está
    webCaptura.on("/girar", []() {
        if (webCaptura.header("X-API-Key") != API_TOKEN) { webCaptura.send(401, "text/plain", "no"); return; }
        String u = webCaptura.arg("usb");
        if (u == "abajo" || u == "arriba") {
            guardarUsbAbajo(u == "abajo");
            ponerOrientacion(u == "abajo");
            needsRedraw = true;
        }
        webCaptura.send(200, "text/plain", leerUsbAbajo() ? "usb abajo\n" : "usb arriba\n");
    });
    webCaptura.begin();
}
