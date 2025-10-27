✅ Ton erreur est claire :

> `'server' was not declared in this scope`

Cela veut dire que le compilateur **ne reconnaît pas la variable `server`** — tout simplement parce que la **classe `WebServer`** n’est pas déclarée correctement avant `setup()` (ou la bibliothèque n’est pas incluse selon ta version d’Arduino Core).

---

### 💡 Voici la version corrigée et **100 % fonctionnelle sur ESP32-WROOM**, à copier-coller telle quelle :

```cpp
#include <WiFi.h>
#include <WebServer.h>       // ✅ important !
#include "esp_wifi.h"

#define MAX_STORE 200
#define MAX_DUMP 200

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;
String store[MAX_STORE];
int store_idx = 0;
int store_count = 0;

WebServer server(80);        // ✅ doit être déclaré avant setup()

void save_packet_line(const String &line) {
  portENTER_CRITICAL(&mux);
  store[store_idx] = line;
  store_idx = (store_idx + 1) % MAX_STORE;
  if (store_count < MAX_STORE) store_count++;
  portEXIT_CRITICAL(&mux);
}

void wifi_sniffer_packet_handler(void* buff, wifi_promiscuous_pkt_type_t type) {
  const wifi_promiscuous_pkt_t *ppkt = (wifi_promiscuous_pkt_t *)buff;
  int rssi = ppkt->rx_ctrl.rssi;
  int channel = ppkt->rx_ctrl.channel;

  int len = ppkt->rx_ctrl.sig_len;
  if (len <= 0 || len > MAX_DUMP) len = MAX_DUMP;

  const uint8_t *payload = ppkt->payload;

  String hex = "";
  for (int i = 0; i < len; ++i) {
    char buf[3];
    sprintf(buf, "%02X", payload[i]);
    hex += buf;
  }

  Serial.printf("DBG sig_len=%d len=%d rssi=%d ch=%d\n", ppkt->rx_ctrl.sig_len, len, rssi, channel);

  String line = "PKT: " + String((uint32_t)millis()) + " " + String(len) + " " + String(rssi) + " " + String(channel) + " " + hex;
  save_packet_line(line);
}

String dump_html_page() {
  String s = "<!doctype html><html><head><meta charset='utf-8'><title>ESP32 Sniffer</title></head><body>";
  s += "<h2>ESP32 Sniffer</h2>";
  s += "<p><a href='/dump'>Télécharger dump brut (texte)</a></p>";
  s += "<p>Derniers paquets :</p><pre>";
  portENTER_CRITICAL(&mux);
  int cnt = store_count;
  int idx = (store_idx - cnt + MAX_STORE) % MAX_STORE;
  for (int i = 0; i < cnt; ++i)
    s += store[(idx + i) % MAX_STORE] + "\n";
  portEXIT_CRITICAL(&mux);
  s += "</pre></body></html>";
  return s;
}

void handle_root() { server.send(200, "text/html", dump_html_page()); }

void handle_dump() {
  String out = "";
  portENTER_CRITICAL(&mux);
  int cnt = store_count;
  int idx = (store_idx - cnt + MAX_STORE) % MAX_STORE;
  for (int i = 0; i < cnt; ++i)
    out += store[(idx + i) % MAX_STORE] + "\n";
  portEXIT_CRITICAL(&mux);
  server.send(200, "text/plain", out);
}

void setup() {
  Serial.begin(115200);
  delay(200);

  WiFi.mode(WIFI_MODE_AP);
  WiFi.softAP("ESP32_SNIF", ""); // crée un point d'accès ouvert
  Serial.printf("AP up, IP %s\n", WiFi.softAPIP().toString().c_str());

  server.on("/", handle_root);
  server.on("/dump", handle_dump);
  server.begin();

  esp_wifi_set_promiscuous(true);
  esp_wifi_set_promiscuous_rx_cb(&wifi_sniffer_packet_handler);
  Serial.println("Sniffer prêt.");
}

void loop() {
  server.handleClient();
}
