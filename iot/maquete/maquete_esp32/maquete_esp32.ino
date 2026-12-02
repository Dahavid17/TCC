/*
 * Marketplace Rural — Estufa Inteligente + Fazenda Inteligente (ESP32 DevKit V1)
 *
 * A placa controla os 4 relés SOZINHA (funciona mesmo sem internet) e envia tudo para a
 * Gestão da Fazenda do site (buzzcodex.com.br), direto por HTTPS, sem computador ligado:
 *
 *   estação + relés -> backend/iot/receber.php
 *                      umidade do solo (%), temperatura e umidade do ar (DHT11),
 *                      luminosidade (lx), gás/fumaça (MQ-2, % da escala) e o estado dos relés
 *   silo            -> backend/iot/armazenamento_receber.php
 *                      distância do HC-SR04 (o site calcula nível %, toneladas e sacas)
 *
 * Os dois usam o cabeçalho X-Token-Dispositivo. Para ter o token:
 *   1. Grave este programa e abra o Monitor Serial (115200). Anote o "Codigo da placa".
 *   2. No site: Gestão da Fazenda > Conectar ESP32 > informe o código > copie o token.
 *   3. Cole o token em TOKEN_DISPOSITIVO, coloque a rede Wi-Fi e grave de novo.
 *
 * Bibliotecas (Arduino IDE > Gerenciar bibliotecas):
 *   "DHT sensor library" (Adafruit) + "Adafruit Unified Sensor".
 * Placa: "ESP32 Dev Module". Guia de montagem: docs/maquete.md e docs/iot.md
 */

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <DHT.h>


// ============================================================
// 0. CONEXÃO COM O SITE (preencha antes de gravar)
// ============================================================
// Use o roteador do celular (hotspot) no dia da banca. O ESP32 só enxerga rede 2,4 GHz.
const char* WIFI_SSID  = "NOME_DA_REDE";
const char* WIFI_SENHA = "SENHA_DA_REDE";

// Token mostrado UMA vez ao conectar a placa no site. Não publique este arquivo com ele.
const char* TOKEN_DISPOSITIVO = "COLE_AQUI_O_TOKEN_DA_PLACA";

// Código da placa. Vazio = gerado pelo MAC do ESP32 (ex.: ESP32-MR-1A2B3C), aparece no Serial.
// Se a placa já foi conectada no site com outro código, escreva-o aqui (ex.: "ESP32-MR-88CDA7").
const char* CODIGO_FIXO = "";

// Código do silo. O site cria o SILO-01 sozinho ao conectar a placa (Plano Pro); se ele
// avisar outro código (ex.: SILO-02), troque aqui.
const char* CODIGO_SILO = "SILO-01";

const char* URL_ESTACAO = "https://buzzcodex.com.br/backend/iot/receber.php";
const char* URL_SILO    = "https://buzzcodex.com.br/backend/iot/armazenamento_receber.php";

constexpr unsigned long ENVIO_ESTACAO_MS = 10000; // estação + relés a cada 10 s
constexpr unsigned long ENVIO_SILO_MS    = 15000; // silo sem mudança a cada 15 s
constexpr float         MUDANCA_SILO_CM  = 1.0;   // mexeu >= 1 cm? envia o silo na hora
constexpr unsigned long WIFI_RETENTAR_MS = 30000; // sem rede: tenta reconectar a cada 30 s


// ============================================================
// 1. PINAGEM EXATA DO ESQUEMA ELÉTRICO (ESP32 DevKit V1)
// ============================================================
// Sensores analógicos (ADC1 - compatíveis com Wi-Fi)
constexpr int PINO_LDR   = 34;  // D34 - Luz (LDR para GND + pull-up 10k)
constexpr int PINO_SOLO  = 35;  // D35 - Solo (HW-080 + HW-103)
constexpr int PINO_GAS   = 32;  // D32 - Gás (MQ-2 via divisor 10k/20k)


// Projeto 2 - Maquete da Fazenda
constexpr int PINO_LED   = 25;  // D25 - LED vermelho da lavoura (via R4 220R)
constexpr int PINO_TRIG  = 26;  // D26 - HC-SR04 TRIG (silo de grãos)
constexpr int PINO_ECHO  = 27;  // D27 - HC-SR04 ECHO (via divisor 1k/2k)
constexpr int PINO_DHT   = 4;   // D4  - DHT11 estação clima (pull-up R7 10k)


// Módulo 4 Relés (ajuste os nomes se quiser trocar o que cada relé controla)
constexpr int RELE_IN1   = 19;  // D19 -> Irrigação (HW-080)
constexpr int RELE_IN2   = 18;  // D18 -> Iluminação da estufa (LDR)
constexpr int RELE_IN3   = 17;  // TX2 -> Exaustor / Alarme de gás (MQ-2)
constexpr int RELE_IN4   = 16;  // RX2 -> Ventilação / Resfriamento (DHT11)


// ============================================================
// 2. CONFIGURAÇÕES E CALIBRAÇÃO
// ============================================================
#define DHTTYPE DHT11
DHT dht(PINO_DHT, DHTTYPE);


// Módulos de 4 relés geralmente acionam em LOW.
// Se o seu módulo acionar em HIGH, inverta os dois valores abaixo.
constexpr uint8_t RELE_LIGA    = LOW;
constexpr uint8_t RELE_DESLIGA = HIGH;


// --- Solo (0 = muito úmido / na água, 4095 = totalmente seco) ---
constexpr int SOLO_SECO_LIGA     = 2700; // Liga irrigação acima deste valor
constexpr int SOLO_UMIDO_DESLIGA = 2100; // Desliga irrigação abaixo deste valor
// Para o site mostrar a umidade em %: leia o valor do Serial com o sensor no ar (seco)
// e dentro de um copo d'água (molhado) e anote aqui.
constexpr int SOLO_BRUTO_SECO    = 4095;
constexpr int SOLO_BRUTO_MOLHADO = 1200;


// --- Luz / LDR com pull-up 10k (0 = luz forte, 4095 = escuro total) ---
constexpr int LDR_ESCURO_LIGA    = 2500; // Liga LED e Relé de luz quando escurecer
constexpr int LDR_CLARO_DESLIGA  = 1900; // Desliga quando clarear


// --- Gás MQ-2 (0 a 4095 - sobe com fumaça/GLP/metano) ---
constexpr int GAS_ALERTA_LIGA    = 1500; // Liga exaustor
constexpr int GAS_SEGURO_DESLIGA = 1200; // Desliga exaustor


// --- Clima DHT11 ---
constexpr float TEMP_LIGA_VENT    = 30.0; // °C para ligar ventilação
constexpr float TEMP_DESLIGA_VENT = 28.0; // °C para desligar ventilação


// --- Silo de grãos (HC-SR04 montado na tampa) ---
// Meça na sua maquete a distância (cm) da tampa até o fundo (vazio) e até o topo (cheio)
constexpr float SILO_DIST_VAZIO_CM = 25.0; // Distância maior = silo vazio
constexpr float SILO_DIST_CHEIO_CM = 4.0;  // Distância menor = silo cheio
constexpr int   SILO_ALERTA_BAIXO  = 20;   // Alerta abaixo de 20%
// O site recebe a distância já descontando SILO_DIST_CHEIO_CM. Por isso, no cadastro do silo
// (Gestão Rural > Silos), a "altura útil" deve ser VAZIO - CHEIO = 25 - 4 = 21 cm.
// Se mudar os dois valores acima, ajuste a altura útil no site também.


// Estados atuais dos atuadores (para histerese - evita relé "batendo")
bool stIrrigacao = false;
bool stLuz       = false;
bool stExaustor  = false;
bool stVentilad  = false;


unsigned long ultimoCiclo = 0;
constexpr unsigned long INTERVALO_MS = 2000; // 2s (mínimo recomendado p/ DHT11)

String codigoPlaca;
unsigned long ultimoEnvioEstacao = 0;
unsigned long ultimoEnvioSilo    = 0;
unsigned long ultimaTentativaWifi = 0;
float distanciaEnviada = -100;
bool enviouAlgumaVez = false;


// ============================================================
// FUNÇÕES AUXILIARES
// ============================================================
int lerMediaAnalogica(int pino, int amostras = 8) {
  long soma = 0;
  for (int i = 0; i < amostras; i++) {
    soma += analogRead(pino);
    delay(2);
  }
  return soma / amostras;
}


float lerDistanciaSiloCM() {
  digitalWrite(PINO_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PINO_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PINO_TRIG, LOW);


  // Timeout de 30 ms (~5 metros)
  unsigned long duracao = pulseIn(PINO_ECHO, HIGH, 30000);
  if (duracao == 0) return -1.0;


  return (duracao * 0.0343f) / 2.0f;
}


int calcularNivelSiloPct(float distanciaCM) {
  if (distanciaCM < 0) return -1;
  float pct = (SILO_DIST_VAZIO_CM - distanciaCM) * 100.0f /
              (SILO_DIST_VAZIO_CM - SILO_DIST_CHEIO_CM);
  if (pct < 0)   pct = 0;
  if (pct > 100) pct = 100;
  return static_cast<int>(pct + 0.5f);
}


void atualizarRele(int pino, bool ligar) {
  digitalWrite(pino, ligar ? RELE_LIGA : RELE_DESLIGA);
}


// --- Conversões para as unidades que o site mostra ---

// Solo: valor bruto -> % de umidade (mais água = valor bruto MENOR).
float soloParaPct(int bruto) {
  float pct = (float)(SOLO_BRUTO_SECO - bruto) * 100.0f / (SOLO_BRUTO_SECO - SOLO_BRUTO_MOLHADO);
  return constrain(pct, 0.0f, 100.0f);
}

// LDR ligado ao GND com pull-up de 10k: a tensão no pino é a tensão sobre o LDR.
// Resistência do LDR -> lux aproximado (curva de um fotoresistor GL55xx).
float ldrParaLux(int bruto) {
  const float GAMMA = 0.7f, RL10 = 50.0f, VCC = 3.3f;
  float tensao = bruto / 4095.0f * VCC;
  if (tensao >= VCC - 0.001f) return 0;        // escuro total
  if (tensao <= 0.001f) return 100000;         // luz muito forte
  float resistencia = 10000.0f * tensao / (VCC - tensao);
  float lux = pow(RL10 * 1e3f * pow(10.0f, GAMMA) / resistencia, 1.0f / GAMMA);
  return constrain(lux, 0.0f, 100000.0f);
}

// MQ-2: sem calibração em ppm, o site mostra a leitura em % da escala do sensor.
float gasParaPct(int bruto) {
  return constrain(bruto * 100.0f / 4095.0f, 0.0f, 100.0f);
}


// ============================================================
// WI-FI E ENVIO PARA O SITE
// ============================================================
// Nunca trava o loop: sem rede, os relés continuam funcionando e o envio é pulado.
void iniciarWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_SENHA);
  ultimaTentativaWifi = millis();

  Serial.printf("Conectando ao Wi-Fi \"%s\"", WIFI_SSID);
  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 10000) {
    delay(300);
    Serial.print(".");
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf(" conectado! IP: %s\n", WiFi.localIP().toString().c_str());
  } else {
    Serial.println(" sem conexao (a placa segue funcionando e tenta de novo depois).");
  }
}

bool wifiPronto() {
  if (WiFi.status() == WL_CONNECTED) return true;
  if (millis() - ultimaTentativaWifi >= WIFI_RETENTAR_MS) {
    ultimaTentativaWifi = millis();
    Serial.println("[WI-FI] sem conexao, tentando reconectar...");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_SENHA);
  }
  return false;
}

// POST JSON com o token da placa. Aceita https:// (site) e http:// (servidor local).
int enviarJson(const char* url, const String& json) {
  if (!wifiPronto()) return -1;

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

  http.setTimeout(8000);
  http.addHeader("Content-Type", "application/json");
  http.addHeader("X-Token-Dispositivo", TOKEN_DISPOSITIVO);

  int codigo = http.POST(json);
  String resposta = http.getString();
  http.end();

  Serial.printf("  -> site respondeu HTTP %d %s\n", codigo, resposta.c_str());
  if (codigo == 401) {
    Serial.println("  !! Token recusado: conecte a placa no site e cole o token novo em TOKEN_DISPOSITIVO.");
  }
  return codigo;
}

void enviarEstacao(float solo, float tempAr, float umidadeAr, float lux, float gas) {
  String json = "{\"dispositivo\":\"" + codigoPlaca + "\"";
  json += ",\"umidade_solo\":" + String(solo, 1);
  json += ",\"luminosidade\":" + String(lux, 0);
  json += ",\"gas\":" + String(gas, 1);
  if (!isnan(tempAr) && !isnan(umidadeAr)) {
    json += ",\"temperatura\":" + String(tempAr, 1);
    json += ",\"umidade_ar\":" + String(umidadeAr, 1);
  }
  json += ",\"atuadores\":{";
  json += "\"irrigacao\":" + String(stIrrigacao ? "true" : "false");
  json += ",\"luz\":" + String(stLuz ? "true" : "false");
  json += ",\"exaustor\":" + String(stExaustor ? "true" : "false");
  json += ",\"ventilacao\":" + String(stVentilad ? "true" : "false");
  json += "}}";

  Serial.println("[SITE] estacao + reles");
  enviarJson(URL_ESTACAO, json);
}

void enviarSilo(float distancia) {
  // 0 cm = cheio (grãos a SILO_DIST_CHEIO_CM do sensor); 21 cm = vazio.
  float distUtil = max(0.0f, distancia - SILO_DIST_CHEIO_CM);

  String json = "{\"dispositivo\":\"" + codigoPlaca + "\",\"codigo\":\"";
  json += CODIGO_SILO;
  json += "\",\"distancia_cm\":" + String(distUtil, 1) + "}";

  Serial.println("[SITE] silo");
  enviarJson(URL_SILO, json);
}


// ============================================================
// SETUP
// ============================================================
void setup() {
  Serial.begin(115200);


  // Configura ADC do ESP32 para faixa completa (0 ~ 3,3V em 12 bits: 0..4095)
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);


  dht.begin();


  // Entradas e saídas
  pinMode(PINO_LDR, INPUT);
  pinMode(PINO_SOLO, INPUT);
  pinMode(PINO_GAS, INPUT);
  pinMode(PINO_TRIG, OUTPUT);
  pinMode(PINO_ECHO, INPUT);


  pinMode(PINO_LED, OUTPUT);
  digitalWrite(PINO_LED, LOW);


  // Inicializa todos os 4 relés DESLIGADOS antes de definir como OUTPUT
  int reles[] = {RELE_IN1, RELE_IN2, RELE_IN3, RELE_IN4};
  for (int pino : reles) {
    digitalWrite(pino, RELE_DESLIGA);
    pinMode(pino, OUTPUT);
  }


  Serial.println("\n=== Estufa Inteligente + Fazenda Inteligente (ESP32) ===");

  // Código da placa: fixo ou a partir do MAC (é o que se digita em "Conectar ESP32" no site).
  if (strlen(CODIGO_FIXO) > 0) {
    codigoPlaca = CODIGO_FIXO;
  } else {
    uint64_t mac = ESP.getEfuseMac();
    char buf[24];
    snprintf(buf, sizeof(buf), "ESP32-MR-%02X%02X%02X",
             (uint8_t)(mac >> 24), (uint8_t)(mac >> 32), (uint8_t)(mac >> 40));
    codigoPlaca = buf;
  }
  Serial.printf("Codigo da placa: %s  (use em Gestao da Fazenda > Conectar ESP32)\n", codigoPlaca.c_str());

  iniciarWifi();

  Serial.println("Aguarde ~20-30s para estabilizacao do aquecedor do MQ-2.\n");
}


// ============================================================
// LOOP PRINCIPAL
// ============================================================
void loop() {
  unsigned long agora = millis();
  if (agora - ultimoCiclo < INTERVALO_MS) return;
  ultimoCiclo = agora;


  // 1. Leitura dos sensores
  int leituraLuz   = lerMediaAnalogica(PINO_LDR);
  int leituraSolo  = lerMediaAnalogica(PINO_SOLO);
  int leituraGas   = lerMediaAnalogica(PINO_GAS);
  float umidadeAr  = dht.readHumidity();
  float tempAr     = dht.readTemperature();
  float distSilo   = lerDistanciaSiloCM();
  int nivelSiloPct = calcularNivelSiloPct(distSilo);

  // Guarda os estados para saber se algum relé mudou neste ciclo.
  bool antes[4] = {stIrrigacao, stLuz, stExaustor, stVentilad};


  // 2. Lógica de automação com histerese
  // --- Irrigação (Solo -> Relé IN1) ---
  if (leituraSolo >= SOLO_SECO_LIGA)      stIrrigacao = true;
  else if (leituraSolo <= SOLO_UMIDO_DESLIGA) stIrrigacao = false;
  atualizarRele(RELE_IN1, stIrrigacao);


  // --- Iluminação (LDR -> Relé IN2 + LED da lavoura D25) ---
  if (leituraLuz >= LDR_ESCURO_LIGA)      stLuz = true;
  else if (leituraLuz <= LDR_CLARO_DESLIGA) stLuz = false;
  atualizarRele(RELE_IN2, stLuz);
  digitalWrite(PINO_LED, stLuz ? HIGH : LOW);


  // --- Gás / Fumaça (MQ-2 -> Relé IN3) ---
  if (leituraGas >= GAS_ALERTA_LIGA)      stExaustor = true;
  else if (leituraGas <= GAS_SEGURO_DESLIGA) stExaustor = false;
  atualizarRele(RELE_IN3, stExaustor);


  // --- Clima (DHT11 -> Relé IN4) ---
  if (!isnan(tempAr)) {
    if (tempAr >= TEMP_LIGA_VENT)         stVentilad = true;
    else if (tempAr <= TEMP_DESLIGA_VENT) stVentilad = false;
    atualizarRele(RELE_IN4, stVentilad);
  }

  bool releMudou = antes[0] != stIrrigacao || antes[1] != stLuz ||
                   antes[2] != stExaustor  || antes[3] != stVentilad;


  // 3. Relatório no Monitor Serial
  Serial.println("--------------------------------------------------");
  Serial.printf("Solo (D35): %4d (%.0f%%) | Irrigacao (IN1): %s\n",
                leituraSolo, soloParaPct(leituraSolo), stIrrigacao ? "LIGADA" : "DESLIGADA");
  Serial.printf("Luz  (D34): %4d (%.0f lx) | Luz/LED   (IN2/D25): %s\n",
                leituraLuz, ldrParaLux(leituraLuz), stLuz ? "LIGADA" : "DESLIGADA");
  Serial.printf("Gas  (D32): %4d (%.0f%%) | Exaustor  (IN3): %s\n",
                leituraGas, gasParaPct(leituraGas), stExaustor ? "LIGADO" : "DESLIGADO");


  if (isnan(tempAr) || isnan(umidadeAr)) {
    Serial.println("Clima (D4): ERRO na leitura do DHT11");
  } else {
    Serial.printf("Clima (D4): %.1f C | %.1f %% | Ventilacao (IN4): %s\n",
                  tempAr, umidadeAr, stVentilad ? "LIGADA" : "DESLIGADA");
  }


  if (distSilo < 0) {
    Serial.println("Silo (D26/27): ERRO na leitura do HC-SR04");
  } else {
    Serial.printf("Silo (D26/27): %.1f cm | Nivel: %d%%%s\n",
                  distSilo, nivelSiloPct,
                  (nivelSiloPct <= SILO_ALERTA_BAIXO) ? " [ALERTA: SILO BAIXO]" : "");
  }


  // 4. Envio para o site (Gestão da Fazenda)
  // Estação: a cada ENVIO_ESTACAO_MS ou na hora em que algum relé muda.
  if (!enviouAlgumaVez || releMudou || millis() - ultimoEnvioEstacao >= ENVIO_ESTACAO_MS) {
    ultimoEnvioEstacao = millis();
    enviouAlgumaVez = true;
    enviarEstacao(soloParaPct(leituraSolo), tempAr, umidadeAr,
                  ldrParaLux(leituraLuz), gasParaPct(leituraGas));
  }

  // Silo: quando o nível mexe (>= 1 cm) ou a cada ENVIO_SILO_MS.
  if (distSilo >= 0) {
    bool mudou = fabs(distSilo - distanciaEnviada) >= MUDANCA_SILO_CM;
    if (mudou || millis() - ultimoEnvioSilo >= ENVIO_SILO_MS) {
      ultimoEnvioSilo = millis();
      distanciaEnviada = distSilo;
      enviarSilo(distSilo);
    }
  }
}
