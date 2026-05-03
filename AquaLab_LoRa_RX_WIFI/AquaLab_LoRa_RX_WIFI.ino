#include <Wire.h>
#include "HT_SSD1306Wire.h"
#include "LoRaWan_APP.h"
#include <WiFi.h>
#include <WebServer.h>
#include <HTTPClient.h>

// ================= WIFI =================
const char* ssid = "Shift APPens";
const char* password = "Sh1ftMeBaby!";

// ================= API =================
const char* apiUrl = "http://192.168.20.76:9080/api/readings";
const char* apiKey = "aqualab-sensor-secret-123";

WebServer server(80);

// ================= OLED =================
static SSD1306Wire display(0x3c,
                           500000,
                           SDA_OLED,
                           SCL_OLED,
                           GEOMETRY_128_64,
                           RST_OLED);

// ================= LORA =================
#define RF_FREQUENCY 868000000

static RadioEvents_t RadioEvents;

bool lora_idle = true;

// ================= DATA =================
String deviceId = "--";
String tempVal = "--";
String humVal  = "--";
String tdsVal  = "--";
String turbVal = "--";

int16_t rssiVal = 0;
int8_t snrVal = 0;

bool hasValidData = false;

// ================= API TIMER =================
const unsigned long API_SEND_INTERVAL = 5000; // 5 segundos
unsigned long lastApiSend = 0;

// ================= POWER =================
void VextON() {
  pinMode(Vext, OUTPUT);
  digitalWrite(Vext, LOW);
}

// ================= WIFI =================
void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  Serial.println();
  Serial.println("========== WIFI ==========");
  Serial.println("[WIFI] A ligar ao WiFi...");
  Serial.print("[WIFI] SSID: ");
  Serial.println(ssid);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  display.clear();
  display.setTextAlignment(TEXT_ALIGN_CENTER);
  display.setFont(ArialMT_Plain_16);
  display.drawString(64, 18, "WiFi");
  display.drawString(64, 38, "Connecting...");
  display.display();

  int tentativas = 0;

  while (WiFi.status() != WL_CONNECTED && tentativas < 30) {
    delay(500);
    Serial.print(".");
    tentativas++;
  }

  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("[WIFI] Ligado com sucesso!");
    Serial.print("[WIFI] IP ESP32: ");
    Serial.println(WiFi.localIP());
    Serial.print("[WIFI] RSSI WiFi: ");
    Serial.println(WiFi.RSSI());

    display.clear();
    display.setTextAlignment(TEXT_ALIGN_CENTER);
    display.setFont(ArialMT_Plain_10);
    display.drawString(64, 18, "WiFi ligado");
    display.drawString(64, 34, WiFi.localIP().toString());
    display.display();

    delay(1500);
  } else {
    Serial.println("[WIFI] ERRO: Falha ao ligar WiFi.");

    display.clear();
    display.setTextAlignment(TEXT_ALIGN_CENTER);
    display.setFont(ArialMT_Plain_10);
    display.drawString(64, 26, "Falha WiFi");
    display.display();

    delay(1500);
  }

  Serial.println("==========================");
  Serial.println();
}

// ================= JSON =================
String makeJson() {
  String json = "{";

  json += "\"deviceId\":\"";
  json += deviceId;
  json += "\",";

  json += "\"temperature\":";
  json += tempVal;
  json += ",";

  json += "\"humidity\":";
  json += humVal;
  json += ",";

  json += "\"tds\":";
  json += tdsVal;
  json += ",";

  json += "\"turbidity\":";
  json += turbVal;
  json += ",";

  json += "\"rssi\":";
  json += String(rssiVal);
  json += ",";

  json += "\"snr\":";
  json += String(snrVal);

  json += "}";

  return json;
}

// ================= SEND TO API =================
void sendToApi() {
  Serial.println();
  Serial.println("========== API SEND START ==========");

  if (!hasValidData) {
    Serial.println("[API] ERRO: Ainda nao existem dados validos para enviar.");
    Serial.println("[API] O RX ainda nao recebeu nenhuma mensagem LoRa valida.");
    Serial.println("========== API SEND END ==========");
    Serial.println();
    return;
  }

  Serial.println("[API] Existem dados validos para enviar.");

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[WIFI] WiFi desligado. A tentar reconectar...");
    connectWiFi();
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[API] ERRO: Sem WiFi. Dados NAO enviados.");
    Serial.println("========== API SEND END ==========");
    Serial.println();
    return;
  }

  Serial.print("[WIFI] Ligado. IP do ESP32: ");
  Serial.println(WiFi.localIP());

  String jsonData = makeJson();

  Serial.println("[API] URL:");
  Serial.println(apiUrl);

  Serial.println("[API] Header usado:");
  Serial.println("X-API-Key: aqualab-sensor-secret-123");

  Serial.println("[API] JSON que vai ser enviado:");
  Serial.println(jsonData);

  HTTPClient http;

  Serial.println("[API] A iniciar ligacao HTTP...");

  bool httpStarted = http.begin(apiUrl);

  if (!httpStarted) {
    Serial.println("[API] ERRO: http.begin() falhou. URL invalido ou problema de memoria.");
    Serial.println("========== API SEND END ==========");
    Serial.println();
    return;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("Accept", "application/json");
  http.addHeader("X-API-Key", apiKey);

  Serial.println("[API] A enviar POST...");

  unsigned long startTime = millis();

  int httpResponseCode = http.POST(jsonData);

  unsigned long duration = millis() - startTime;

  Serial.print("[API] Tempo do pedido: ");
  Serial.print(duration);
  Serial.println(" ms");

  Serial.print("[API] HTTP Code: ");
  Serial.println(httpResponseCode);

  if (httpResponseCode > 0) {
    String response = http.getString();

    Serial.println("[API] Resposta recebida:");
    Serial.println(response);

    if (httpResponseCode >= 200 && httpResponseCode < 300) {
      Serial.println("[API] SUCESSO: Dados enviados com sucesso.");
    } else if (httpResponseCode == 400) {
      Serial.println("[API] ERRO 400: Pedido invalido.");
    } else if (httpResponseCode == 401) {
      Serial.println("[API] ERRO 401: API Key invalida ou nao autorizada.");
    } else if (httpResponseCode == 403) {
      Serial.println("[API] ERRO 403: Acesso proibido. Verifica a X-API-Key.");
    } else if (httpResponseCode == 404) {
      Serial.println("[API] ERRO 404: Endpoint nao encontrado.");
    } else if (httpResponseCode == 422) {
      Serial.println("[API] ERRO 422: Dados invalidos para a API.");
    } else if (httpResponseCode >= 500) {
      Serial.println("[API] ERRO 500+: Erro interno na API.");
    } else {
      Serial.println("[API] Resposta HTTP recebida, mas nao e sucesso 2xx.");
    }
  } else {
    Serial.println("[API] ERRO: Falha na ligacao HTTP.");
    Serial.print("[API] Detalhe: ");
    Serial.println(http.errorToString(httpResponseCode));
  }

  http.end();

  Serial.println("========== API SEND END ==========");
  Serial.println();
}

// ================= OLED =================
void showDisplay() {
  display.clear();

  display.setTextAlignment(TEXT_ALIGN_LEFT);
  display.setFont(ArialMT_Plain_10);

  display.drawString(0, 0,
                     "DEV : " + deviceId);

  display.drawString(0, 12,
                     "TEMP: " + tempVal + " C");

  display.drawString(0, 24,
                     "HUM : " + humVal + " %");

  display.drawString(0, 36,
                     "TDS : " + tdsVal + " ppm");

  display.drawString(0, 48,
                     "TURB: " + turbVal + " %");

  display.display();
}

// ================= WEBSITE =================
void handleRoot() {
  String html = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta name="viewport" content="width=device-width, initial-scale=1">
<meta http-equiv="refresh" content="2">
<title>AquaLab</title>

<style>
body{
  background:#0f172a;
  color:white;
  font-family:Arial;
  text-align:center;
  margin-top:40px;
}

.card{
  width:320px;
  margin:auto;
  background:#1e293b;
  padding:25px;
  border-radius:20px;
}

.title{
  font-size:36px;
  color:#38bdf8;
  margin-bottom:30px;
}

.value{
  font-size:24px;
  margin:18px;
}
</style>

</head>
<body>

<div class="card">

<div class="title">AquaLab</div>

<div class="value">
📟 DEVICE:
)rawliteral" + deviceId + R"rawliteral(
</div>

<div class="value">
🌡 TEMP:
)rawliteral" + tempVal + R"rawliteral(
°C
</div>

<div class="value">
💧 HUM:
)rawliteral" + humVal + R"rawliteral(
%
</div>

<div class="value">
🧪 TDS:
)rawliteral" + tdsVal + R"rawliteral(
ppm
</div>

<div class="value">
🌊 TURB:
)rawliteral" + turbVal + R"rawliteral(
%
</div>

<div class="value">
📡 RSSI:
)rawliteral" + String(rssiVal) + R"rawliteral(
</div>

<div class="value">
📶 SNR:
)rawliteral" + String(snrVal) + R"rawliteral(
</div>

</div>

</body>
</html>
)rawliteral";

  server.send(200, "text/html", html);
}

// ================= LORA RX =================
void OnRxDone(uint8_t *payload,
              uint16_t size,
              int16_t rssi,
              int8_t snr) {

  char buffer[256];

  if (size >= sizeof(buffer)) {
    size = sizeof(buffer) - 1;
  }

  memcpy(buffer, payload, size);
  buffer[size] = '\0';

  String msg = String(buffer);

  Serial.println();
  Serial.println("========== LORA RX ==========");
  Serial.println("[LORA] Mensagem recebida:");
  Serial.println(msg);
  Serial.print("[LORA] RSSI: ");
  Serial.println(rssi);
  Serial.print("[LORA] SNR: ");
  Serial.println(snr);

  // Formato esperado:
  // deviceId|temperature|humidity|tds|turbidity
  //
  // Exemplo:
  // AquaLab_TX_01|24.5|60|320|15

  int p1 = msg.indexOf('|');
  int p2 = msg.indexOf('|', p1 + 1);
  int p3 = msg.indexOf('|', p2 + 1);
  int p4 = msg.indexOf('|', p3 + 1);

  if (p1 > 0 &&
      p2 > 0 &&
      p3 > 0 &&
      p4 > 0) {

    deviceId = msg.substring(0, p1);
    tempVal = msg.substring(p1 + 1, p2);
    humVal = msg.substring(p2 + 1, p3);
    tdsVal = msg.substring(p3 + 1, p4);
    turbVal = msg.substring(p4 + 1);

    rssiVal = rssi;
    snrVal = snr;

    hasValidData = true;

    showDisplay();

    Serial.println("[LORA] Dados separados com sucesso.");
    Serial.print("[LORA] deviceId: ");
    Serial.println(deviceId);
    Serial.print("[LORA] temperature: ");
    Serial.println(tempVal);
    Serial.print("[LORA] humidity: ");
    Serial.println(humVal);
    Serial.print("[LORA] tds: ");
    Serial.println(tdsVal);
    Serial.print("[LORA] turbidity: ");
    Serial.println(turbVal);

    Serial.println("[LORA] JSON atual guardado no RX:");
    Serial.println(makeJson());
  } else {
    Serial.println("[LORA] ERRO: Formato invalido recebido.");
    Serial.println("[LORA] Esperado: deviceId|temperature|humidity|tds|turbidity");
  }

  Serial.println("========== LORA RX END ==========");
  Serial.println();

  lora_idle = true;
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  delay(1000);

  Serial.println();
  Serial.println("==================================");
  Serial.println("AquaLab RX WIFI + LoRa + API");
  Serial.println("==================================");

  VextON();

  delay(100);

  // OLED
  display.init();
  display.clear();
  display.setTextAlignment(TEXT_ALIGN_CENTER);
  display.setFont(ArialMT_Plain_16);
  display.drawString(64, 20, "AquaLab");
  display.drawString(64, 40, "RX");
  display.display();

  delay(2000);

  // WIFI
  connectWiFi();

  // WEBSITE
  server.on("/", handleRoot);
  server.begin();

  Serial.println("[WEB] Servidor HTTP iniciado.");

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("[WEB] Pagina local: http://");
    Serial.println(WiFi.localIP());
  }

  // LORA
  Serial.println("[LORA] A iniciar LoRa...");

  Mcu.begin(HELTEC_BOARD, SLOW_CLK_TPYE);

  RadioEvents.RxDone = OnRxDone;

  Radio.Init(&RadioEvents);

  Radio.SetChannel(RF_FREQUENCY);

  Radio.SetRxConfig(MODEM_LORA,
                    0,
                    7,
                    1,
                    0,
                    8,
                    0,
                    false,
                    0,
                    true,
                    0,
                    0,
                    false,
                    true);

  Serial.println("[LORA] LoRa RX iniciado.");
  Serial.print("[LORA] Frequencia: ");
  Serial.println(RF_FREQUENCY);

  showDisplay();

  Serial.println("[SYSTEM] Setup concluido.");
  Serial.println("[SYSTEM] A aguardar dados LoRa...");
}

// ================= LOOP =================
void loop() {
  server.handleClient();

  Radio.IrqProcess();

  if (millis() - lastApiSend >= API_SEND_INTERVAL) {
    lastApiSend = millis();

    Serial.println();
    Serial.println("[TIMER] Passaram 5 segundos. Vou tentar enviar para a API...");
    sendToApi();
  }

  if (lora_idle) {
    lora_idle = false;
    Radio.Rx(1000);
  }
}