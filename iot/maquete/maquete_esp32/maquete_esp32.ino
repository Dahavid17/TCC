/*
 * Marketplace Rural — Maquete da fazenda (ESP32 real ou Wokwi)
 *
 * Junta a estação da lavoura (projeto original) com o silo de grãos (projeto novo).
 * Guia completo de montagem: docs/maquete.md
 *
 *  ZONA            SENSOR                               ESP32
 *  Lavoura ....... sensor de umidade do solo (AO) ....... GPIO 35 (ADC1)
 *  Estação clima . DHT11 ou DHT22 (temp. e umidade ar) .. GPIO 15
 *                  LDR / módulo fotoresistor (AO) ....... GPIO 34 (ADC1)
 *  Silo .......... HC-SR04 ultrassônico  TRIG ........... GPIO 5
 *                                        ECHO ........... GPIO 18  (com divisor 1k/2k!)
 *                  DHT11 dentro do silo (opcional) ...... GPIO 4
 *  Alertas ....... LED vermelho "solo seco" ............. GPIO 19 (+ resistor 220 Ω)
 *                  LED amarelo "silo baixo" ............. GPIO 21 (+ resistor 220 Ω)
 *
 * Envio: a placa fala DIRETO com o site (HTTPS), sem ponte e sem computador ligado:
 *   - estação  -> backend/iot/receber.php               (umidade solo, temp., umidade ar, luz)
 *   - silo     -> backend/iot/armazenamento_receber.php (distância do ultrassônico)
 * Os dois usam o cabeçalho X-Token-Dispositivo (token gerado em
 * Gestão da Fazenda > Conectar ESP32). Tudo também sai no Monitor Serial (115200).
 *
 * Bibliotecas (Arduino IDE > Gerenciar bibliotecas): "DHT sensor library for ESPx".
 * Placa: "ESP32 Dev Module".
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "DHTesp.h"

// ============================ 1. CONFIGURAÇÃO ============================

// 1 = rodando no Wokwi (potenciômetro no lugar do sensor de solo, rede Wokwi-GUEST).
// 0 = placa de verdade na maquete.
#define SIMULACAO_WOKWI 0

#define CODIGO_DISPOSITIVO "ESP32-MR-88CDA7"
// Token mostrado UMA vez ao conectar a placa no site. Não publique este arquivo com ele.
const char* TOKEN_DISPOSITIVO = "COLE_AQUI_O_TOKEN_DA_PLACA";

const char* URL_ESTACAO = "https://buzzcodex.com.br/backend/iot/receber.php";
const char* URL_SILO    = "https://buzzcodex.com.br/backend/iot/armazenamento_receber.php";

#if SIMULACAO_WOKWI
const char* WIFI_SSID  = "Wokwi-GUEST";
const char* WIFI_SENHA = "";
#else
// Use o roteador do celular (hotspot) no dia da banca. O ESP32 só enxerga rede 2,4 GHz.
const char* WIFI_SSID  = "NOME_DA_REDE";
const char* WIFI_SENHA = "SENHA_DA_REDE";
#endif

// Sensor de clima: DHTesp::DHT11 (azul, mais barato) ou DHTesp::DHT22 (branco, mais preciso).
#if SIMULACAO_WOKWI
#define TIPO_DHT DHTesp::DHT22
#else
#define TIPO_DHT DHTesp::DHT11
#endif

// DHT11 extra dentro do silo (temperatura dos grãos). 0 = não montado.
#define TEM_DHT_SILO 0

// ---- Silo ----
// Código do silo. O site cria o SILO-01 sozinho ao conectar a placa (Plano Pro); se ele avisar
// outro código (ex.: SILO-02, quando você já tem um SILO-01), troque aqui.
const char* CODIGO_SILO = "SILO-01";
// O HC-SR04 não mede menos de ~2-3 cm. Por isso o "cheio" da maquete é quando os grãos
// chegam a ZONA_MORTA_CM do sensor. No cadastro do silo, a "altura útil (cm)" deve ser:
//   (distância do sensor até o fundo do pote, com o pote vazio) - ZONA_MORTA_CM
// O Monitor Serial mostra a distância medida — use-a com o pote vazio para descobrir.
const float ZONA_MORTA_CM = 3.0;
const float NIVEL_BAIXO_PCT = 20.0;   // acende o LED amarelo abaixo disso (o site tem seu próprio alerta)
// Altura útil usada SÓ para mostrar o nível no Serial/LED (o site calcula com a altura cadastrada).
const float ALTURA_UTIL_CM = 15.0;

// ---- Solo (calibração) ----
// Leia o valor "bruto" no Monitor Serial com o sensor no ar (seco) e dentro de um copo
// d'água (molhado) e anote aqui. Sensor resistivo (garfo) a 3,3 V costuma dar ~4095 / ~1500.
const int SOLO_BRUTO_SECO    = 4095;
const int SOLO_BRUTO_MOLHADO = 1500;
const float SOLO_SECO_PCT    = 30.0;  // abaixo disso acende o LED vermelho

// ---- Tempos ----
const unsigned long INTERVALO_ESTACAO_MS = 10000;  // envio da estação
const unsigned long INTERVALO_SILO_MS    = 15000;  // envio do silo sem mudança
const unsigned long LEITURA_SILO_MS      = 1000;   // olha o silo a cada 1 s
const float MUDANCA_SILO_CM              = 1.0;    // mexeu >= 1 cm? envia na hora (efeito "ao vivo")

// ---- Pinos ----
const int PINO_DHT       = 15;
const int PINO_DHT_SILO  = 4;
const int PINO_LDR       = 34;
const int PINO_SOLO      = 35;
const int PINO_TRIG      = 5;
const int PINO_ECHO      = 18;
const int PINO_LED_SOLO  = 19;
const int PINO_LED_SILO  = 21;

// ========================================================================

DHTesp dht;
#if TEM_DHT_SILO
DHTesp dhtSilo;
#endif

unsigned long ultimoEnvioEstacao = 0;
unsigned long ultimoEnvioSilo = 0;
unsigned long ultimaLeituraSilo = 0;
float distanciaEnviada = -100;

// ---------------------------- Wi-Fi e HTTP ----------------------------

bool garantirWifi() {
  if (WiFi.status() == WL_CONNECTED) return true;

  Serial.print("Conectando ao Wi-Fi ");
  Serial.print(WIFI_SSID);
  WiFi.mode(WIFI_STA);
#if SIMULACAO_WOKWI
  WiFi.begin(WIFI_SSID, WIFI_SENHA, 6);
#else
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
#endif

  // Tenta por até 15 s; sem rede a maquete continua lendo e mostrando no Serial/LEDs.
  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 15000) {
    delay(300);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.print(" conectado! IP: ");
    Serial.println(WiFi.localIP());
    return true;
  }
  Serial.println(" sem conexão (tento de novo no próximo envio).");
  return false;
}

// POST JSON com o token da placa. Aceita https:// (site) e http:// (servidor local).
int enviarJson(const char* url, const String& json) {
  if (!garantirWifi()) return -1;

  HTTPClient http;
  WiFiClientSecure seguro;
  WiFiClient simples;
  bool ok;

  if (strncmp(url, "https", 5) == 0) {
    // Não confere o certificado do site: simples para um protótipo de TCC.
    // Num produto real, use seguro.setCACert(...) com o certificado raiz do servidor.
    seguro.setInsecure();
    ok = http.begin(seguro, url);
  } else {
    ok = http.begin(simples, url);
  }
  if (!ok) return -1;

  http.setTimeout(10000);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Token-Dispositivo", TOKEN_DISPOSITIVO);

  int codigo = http.POST(json);
  String resposta = http.getString();
  http.end();

  Serial.print("  -> HTTP ");
  Serial.print(codigo);
  Serial.print(" ");
  Serial.println(resposta);
  return codigo;
}

// ------------------------------- Sensores -------------------------------

float lerUmidadeSolo(int* bruto) {
  *bruto = analogRead(PINO_SOLO);
#if SIMULACAO_WOKWI
  return *bruto / 4095.0 * 100.0;   // potenciômetro: 0-100 %
#else
  // Sensor real: mais água = valor MENOR.
  float pct = (float) (SOLO_BRUTO_SECO - *bruto) * 100.0 / (SOLO_BRUTO_SECO - SOLO_BRUTO_MOLHADO);
  return constrain(pct, 0.0, 100.0);
#endif
}

// LDR com resistor de 10 kΩ a 3,3 V (módulo fotoresistor). Valor aproximado em lux.
float lerLuminosidadeLux() {
  const float GAMMA = 0.7, RL10 = 50, VCC = 3.3;
  float tensao = analogRead(PINO_LDR) / 4095.0 * VCC;
#if !SIMULACAO_WOKWI
  // Nos módulos reais a saída AO cai quando a luz aumenta (o contrário do Wokwi).
  tensao = VCC - tensao;
#endif
  if (tensao >= VCC - 0.001) return 0;
  if (tensao <= 0.001) return 100000;
  float resistencia = 10000.0 * tensao / (VCC - tensao);
  float lux = pow(RL10 * 1e3 * pow(10, GAMMA) / resistencia, 1 / GAMMA);
  return constrain(lux, 0.0, 100000.0);
}

// Uma medida do HC-SR04 em cm (ou -1 se não houve eco).
float medirDistanciaUmaVez() {
  digitalWrite(PINO_TRIG, LOW);
  delayMicroseconds(3);
  digitalWrite(PINO_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PINO_TRIG, LOW);

  unsigned long us = pulseIn(PINO_ECHO, HIGH, 30000);  // até ~5 m
  if (us == 0) return -1;
  return us * 0.0343 / 2.0;
}

// Mediana de 7 medidas: grãos têm superfície irregular e o eco "pula" às vezes.
float medirDistanciaSilo() {
  float v[7];
  int n = 0;
  for (int i = 0; i < 7; i++) {
    float d = medirDistanciaUmaVez();
    if (d > 0) v[n++] = d;
    delay(40);
  }
  if (n < 3) return -1;

  for (int i = 1; i < n; i++) {           // ordenação simples
    float x = v[i];
    int j = i - 1;
    while (j >= 0 && v[j] > x) { v[j + 1] = v[j]; j--; }
    v[j + 1] = x;
  }
  return v[n / 2];
}

// ------------------------------- Envios -------------------------------

void enviarEstacao() {
  int bruto;
  float solo = lerUmidadeSolo(&bruto);
  float lux = lerLuminosidadeLux();
  TempAndHumidity ar = dht.getTempAndHumidity();
  bool dhtOk = dht.getStatus() == DHTesp::ERROR_NONE;

  digitalWrite(PINO_LED_SOLO, solo < SOLO_SECO_PCT ? HIGH : LOW);

  String json = "{\"dispositivo\":\"" CODIGO_DISPOSITIVO "\"";
  json += ",\"umidade_solo\":" + String(solo, 1);
  json += ",\"luminosidade\":" + String(lux, 0);
  if (dhtOk) {
    json += ",\"temperatura\":" + String(ar.temperature, 1);
    json += ",\"umidade_ar\":" + String(ar.humidity, 1);
  }
  json += "}";

  Serial.println();
  Serial.print("[LAVOURA/CLIMA] solo ");
  Serial.print(solo, 1);
  Serial.print(" % (bruto ");
  Serial.print(bruto);
  Serial.print(")  luz ");
  Serial.print(lux, 0);
  Serial.print(" lx  ");
  if (dhtOk) {
    Serial.print(ar.temperature, 1);
    Serial.print(" C  ");
    Serial.print(ar.humidity, 1);
    Serial.println(" %UR");
  } else {
    Serial.print("DHT com erro: ");
    Serial.println(dht.getStatusString());
  }

  enviarJson(URL_ESTACAO, json);
}

void enviarSilo(float distancia) {
  // Desconta a zona morta: assim "100 %" é quando os grãos chegam perto do sensor.
  float distUtil = max(0.0f, distancia - ZONA_MORTA_CM);

  String json = "{\"dispositivo\":\"" CODIGO_DISPOSITIVO "\",\"codigo\":\"";
  json += CODIGO_SILO;
  json += "\",\"distancia_cm\":" + String(distUtil, 1);
#if TEM_DHT_SILO
  TempAndHumidity g = dhtSilo.getTempAndHumidity();
  if (dhtSilo.getStatus() == DHTesp::ERROR_NONE) {
    json += ",\"temperatura\":" + String(g.temperature, 1);
  }
#endif
  json += "}";

  Serial.print("[SILO] enviando ");
  Serial.println(json);
  enviarJson(URL_SILO, json);
}

void acompanharSilo() {
  float distancia = medirDistanciaSilo();
  if (distancia < 0) {
    Serial.println("[SILO] sem eco do ultrassônico (confira fios e o divisor do ECHO)");
    return;
  }

  float distUtil = max(0.0f, distancia - ZONA_MORTA_CM);
  float nivel = constrain((ALTURA_UTIL_CM - distUtil) / ALTURA_UTIL_CM * 100.0, 0.0, 100.0);
  digitalWrite(PINO_LED_SILO, nivel < NIVEL_BAIXO_PCT ? HIGH : LOW);

  bool mudou = fabs(distancia - distanciaEnviada) >= MUDANCA_SILO_CM;
  bool venceu = millis() - ultimoEnvioSilo >= INTERVALO_SILO_MS;

  if (mudou || venceu || ultimoEnvioSilo == 0) {
    Serial.print("[SILO] distância ");
    Serial.print(distancia, 1);
    Serial.print(" cm  ->  nível aprox. ");
    Serial.print(nivel, 0);
    Serial.println(" %");
    ultimoEnvioSilo = millis();
    distanciaEnviada = distancia;
    enviarSilo(distancia);
  }
}

// ------------------------------- Programa -------------------------------

void setup() {
  Serial.begin(115200);
  analogReadResolution(12);

  pinMode(PINO_TRIG, OUTPUT);
  pinMode(PINO_ECHO, INPUT);
  pinMode(PINO_LED_SOLO, OUTPUT);
  pinMode(PINO_LED_SILO, OUTPUT);

  // Teste dos LEDs ao ligar (a banca vê que a placa iniciou).
  digitalWrite(PINO_LED_SOLO, HIGH);
  digitalWrite(PINO_LED_SILO, HIGH);
  delay(600);
  digitalWrite(PINO_LED_SOLO, LOW);
  digitalWrite(PINO_LED_SILO, LOW);

  Serial.println();
  Serial.println("Marketplace Rural - maquete (lavoura + clima + silo)");
  Serial.print("Codigo do dispositivo: ");
  Serial.println(CODIGO_DISPOSITIVO);

  dht.setup(PINO_DHT, TIPO_DHT);
#if TEM_DHT_SILO
  dhtSilo.setup(PINO_DHT_SILO, DHTesp::DHT11);
#endif

  garantirWifi();
}

void loop() {
  if (millis() - ultimaLeituraSilo >= LEITURA_SILO_MS || ultimaLeituraSilo == 0) {
    ultimaLeituraSilo = millis();
    acompanharSilo();
  }

  if (millis() - ultimoEnvioEstacao >= INTERVALO_ESTACAO_MS || ultimoEnvioEstacao == 0) {
    ultimoEnvioEstacao = millis();
    enviarEstacao();
  }

  delay(10);
}
