#include <DHT.h>

// ESP32 DevKit V1 (WROOM-32)
// ATENÇÃO: o AO do MQ-6 deve chegar ao ESP32 por divisor de tensão.
// O ESP32 não tolera tensão superior a aproximadamente 3,3 V no ADC.
const uint8_t MQ6_PIN = 34;          // ADC1; entrada somente
const uint8_t DHT_PIN = 4;

#define DHTTYPE DHT11
DHT dht(DHT_PIN, DHTTYPE);

const unsigned long INTERVALO_AMOSTRA_MS = 500;
const unsigned long INTERVALO_DHT_MS = 2100;
const unsigned long AQUECIMENTO_MQ6_MS = 60000; // mínimo prático; datasheet pode exigir mais
const uint8_t NUM_LEITURAS_FILTRO = 15;
const uint8_t NUM_LEITURAS_BASELINE = 40;
const float LIMIAR_GAS_RELATIVO = 1.25f; // 25% acima da linha de base; ajuste em campo

unsigned long ultimaAmostra = 0;
unsigned long ultimaLeituraDHT = 0;
unsigned long inicio = 0;

float temperaturaC = NAN;
int baselineMQ6 = 0;
bool baselineValido = false;

// Descarta o menor e o maior valor para reduzir picos espúrios.
int lerMQ6Filtrado() {
  long soma = 0;
  int menor = 4095;
  int maior = 0;

  for (uint8_t i = 0; i < NUM_LEITURAS_FILTRO; i++) {
    int valor = analogRead(MQ6_PIN);
    soma += valor;
    if (valor < menor) menor = valor;
    if (valor > maior) maior = valor;
    delay(3);
  }

  return (soma - menor - maior) / (NUM_LEITURAS_FILTRO - 2);
}

int calibrarLinhaBaseMQ6() {
  long soma = 0;
  Serial.println("Calibrando MQ-6: mantenha o sensor em ar limpo...");

  for (uint8_t i = 0; i < NUM_LEITURAS_BASELINE; i++) {
    soma += lerMQ6Filtrado();
    delay(50);
  }

  return soma / NUM_LEITURAS_BASELINE;
}

void atualizarDHT(unsigned long agora) {
  if (agora - ultimaLeituraDHT < INTERVALO_DHT_MS) return;

  float novaTemperatura = dht.readTemperature();
  if (!isnan(novaTemperatura)) {
    temperaturaC = novaTemperatura;
  } else {
    Serial.println("AVISO,DHT11,leitura invalida");
  }

  ultimaLeituraDHT = agora;
}

void setup() {
  Serial.begin(115200);
  pinMode(MQ6_PIN, INPUT);
  analogReadResolution(12); // 0 a 4095
  analogSetPinAttenuation(MQ6_PIN, ADC_11db);

  dht.begin();
  inicio = millis();

  Serial.println("Sistema iniciado");
  Serial.println("Aguardando aquecimento do MQ-6...");
  delay(AQUECIMENTO_MQ6_MS);

  baselineMQ6 = calibrarLinhaBaseMQ6();
  baselineValido = baselineMQ6 > 0;

  if (baselineValido) {
    Serial.print("Linha base MQ-6 (ADC): ");
    Serial.println(baselineMQ6);
  } else {
    Serial.println("ERRO,linha base MQ-6 invalida");
  }

  ultimaAmostra = millis();
  ultimaLeituraDHT = millis() - INTERVALO_DHT_MS;
}

void loop() {
  unsigned long agora = millis();
  atualizarDHT(agora);

  if (agora - ultimaAmostra < INTERVALO_AMOSTRA_MS) return;
  ultimaAmostra = agora;

  int leituraMQ6 = lerMQ6Filtrado();
  float indiceGas = NAN;
  bool alarme = false;

  // Este índice é relativo, não é concentração em ppm.
  if (baselineValido) {
    indiceGas = (float)leituraMQ6 / (float)baselineMQ6;
    alarme = indiceGas >= LIMIAR_GAS_RELATIVO;
  }

  Serial.print("DADOS,tempo_ms=");
  Serial.print(agora - inicio);
  Serial.print(",mq6_adc=");
  Serial.print(leituraMQ6);
  Serial.print(",indice_gas=");
  if (isnan(indiceGas)) Serial.print("NA");
  else Serial.print(indiceGas, 3);
  Serial.print(",temperatura_c=");
  if (isnan(temperaturaC)) Serial.print("NA");
  else Serial.print(temperaturaC, 1);
  Serial.print(",alarme=");
  Serial.println(alarme ? "1" : "0");
}
