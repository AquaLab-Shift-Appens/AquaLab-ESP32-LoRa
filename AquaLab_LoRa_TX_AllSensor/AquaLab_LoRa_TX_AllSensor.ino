#include <Wire.h>
#include "HT_SSD1306Wire.h"
#include "LoRaWan_APP.h"
#include <DHT.h>

// ================= DEVICE =================
const char* DEVICE_NAME = "AquaLab_TX_01";

// ================= OLED =================
static SSD1306Wire display(0x3c,
                           500000,
                           SDA_OLED,
                           SCL_OLED,
                           GEOMETRY_128_64,
                           RST_OLED);

// ================= DHT22 =================
#define DHTPIN 3
#define DHTTYPE DHT22

DHT dht(DHTPIN, DHTTYPE);

// ================= TDS =================
#define TDS_PIN 6

float tdsValue = 0;

// ================= TURBIDITY =================
#define TURBIDITY_PIN 7

float turbidityValue = 0;

// ================= LORA =================
#define RF_FREQUENCY 868000000
#define TX_POWER 14

static RadioEvents_t RadioEvents;

bool lora_idle = true;

// ================= DATA =================
float tempC = 0;
int humidity = 0;
int pkt = 0;

// ================= TIMER =================
unsigned long lastSend = 0;

// ================= POWER =================
void VextON() {
  pinMode(Vext, OUTPUT);
  digitalWrite(Vext, LOW);
}

// ================= LORA =================
void OnTxDone(void) {
  lora_idle = true;
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);

  analogReadResolution(12);

  // POWER
  VextON();

  delay(100);

  // OLED
  display.init();
  display.clear();
  display.setTextAlignment(TEXT_ALIGN_CENTER);
  display.setFont(ArialMT_Plain_16);
  display.drawString(64, 20, "AquaLab");
  display.drawString(64, 40, "TX");
  display.display();

  delay(2000);

  // DHT
  dht.begin();

  // LORA
  Mcu.begin(HELTEC_BOARD, SLOW_CLK_TPYE);

  RadioEvents.TxDone = OnTxDone;

  Radio.Init(&RadioEvents);

  Radio.SetChannel(RF_FREQUENCY);

  Radio.SetTxConfig(MODEM_LORA,
                    TX_POWER,
                    0,
                    0,
                    7,
                    1,
                    8,
                    false,
                    true,
                    0,
                    0,
                    false,
                    3000);
}

// ================= LOOP =================
void loop() {
  if (millis() - lastSend > 2000 && lora_idle) {
    lastSend = millis();

    // ================= DHT22 =================
    tempC = dht.readTemperature();
    humidity = dht.readHumidity();

    if (isnan(tempC)) {
      tempC = 0;
    }

    if (isnan(humidity)) {
      humidity = 0;
    }

    // ================= TDS =================
    long tdsTotal = 0;

    for (int i = 0; i < 20; i++) {
      tdsTotal += analogRead(TDS_PIN);
      delay(2);
    }

    int rawTDS = tdsTotal / 20;

    float voltageTDS = rawTDS * 3.3 / 4095.0;

    tdsValue = voltageTDS * 500.0;

    // ================= TURBIDITY =================
    long turbTotal = 0;

    for (int i = 0; i < 20; i++) {
      turbTotal += analogRead(TURBIDITY_PIN);
      delay(2);
    }

    int rawTurbidity = turbTotal / 20;

    turbidityValue = map(rawTurbidity,
                         1500,
                         3500,
                         100,
                         0);

    if (turbidityValue < 0) {
      turbidityValue = 0;
    }

    if (turbidityValue > 100) {
      turbidityValue = 100;
    }

    pkt++;

    // ================= SERIAL =================
    Serial.print("DEVICE: ");
    Serial.println(DEVICE_NAME);

    Serial.print("TEMP: ");
    Serial.println(tempC);

    Serial.print("HUM : ");
    Serial.println(humidity);

    Serial.print("TDS : ");
    Serial.println(tdsValue);

    Serial.print("TURB: ");
    Serial.println(turbidityValue);

    // ================= OLED =================
    display.clear();

    display.setTextAlignment(TEXT_ALIGN_LEFT);
    display.setFont(ArialMT_Plain_10);

    display.drawString(0, 0,
                       "DEV : " + String(DEVICE_NAME));

    display.drawString(0, 12,
                       "TEMP: " + String(tempC, 1) + " C");

    display.drawString(0, 24,
                       "HUM : " + String(humidity) + " %");

    display.drawString(0, 36,
                       "TDS : " + String(tdsValue, 0) + " ppm");

    display.drawString(0, 48,
                       "TURB: " + String(turbidityValue, 0) + " %");

    display.display();

    // ================= SEND =================
    // Formato enviado por LoRa:
    // device_name|temperature|humidity|tds|turbidity

    String msg =
      String(DEVICE_NAME) + "|" +
      String(tempC, 1) + "|" +
      String(humidity) + "|" +
      String(tdsValue, 0) + "|" +
      String(turbidityValue, 0);

    Serial.println("SEND: " + msg);

    Radio.Send((uint8_t*)msg.c_str(), msg.length());

    lora_idle = false;
  }

  Radio.IrqProcess();
}