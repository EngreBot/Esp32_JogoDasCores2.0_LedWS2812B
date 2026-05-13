#include <Adafruit_NeoPixel.h>

// --- Definição de Pinos ---
#define PIN_LED_FITA 16 
#define PIN_BOTAO     4 
#define PIN_RGB_R    17 
#define PIN_RGB_G    18 
#define PIN_RGB_B    19 

#define NUM_LEDS     17
#define MAX_INIMIGOS 10 

Adafruit_NeoPixel fita(NUM_LEDS, PIN_LED_FITA, NEO_GRB + NEO_KHZ800);

// --- Configurações de Cores (R, G, B) ---
uint32_t cores[3];
String nomesCores[] = {"VERMELHO", "VERDE", "AZUL"};
int rgbValores[3][3] = {
  {255, 0, 0},   // 0: Vermelho
  {0, 255, 0},   // 1: Verde
  {0, 0, 255}    // 2: Azul
};

// --- VARIÁVEIS DE AJUSTE DE TEMPO ---
int tempoSorteioBase = 30; // Altere este valor para mudar a velocidade do sorteio (em ms)

// Variáveis para o Sorteio Inteligente
int ultimaCorSorteada = -1;
int repeticoesSeguidas = 0;

enum EstadoSorteio { REPOUSO, SORTEANDO, CARREGADO };
EstadoSorteio estadoAtual = REPOUSO;

int tipoTiroSetado = -1;
unsigned long tempoUltimoGiro = 0;
int contadorGiros = 0;

int inimigoPos[MAX_INIMIGOS], inimigoTipo[MAX_INIMIGOS];
bool inimigoAtivo[MAX_INIMIGOS];
int posTiro = -1;
bool tiroAtivo = false;

float velocidadeJogo = 4000;
int intervaloSpawn = 7000;
unsigned long tempoMovimento = 0, tempoSpawn = 0;

void setup() {
  Serial.begin(115200);
  delay(500);

  pinMode(PIN_BOTAO, INPUT); 
  pinMode(PIN_RGB_R, OUTPUT);
  pinMode(PIN_RGB_G, OUTPUT);
  pinMode(PIN_RGB_B, OUTPUT);
  
  pinMode(2, OUTPUT); digitalWrite(2, LOW);
  pinMode(5, OUTPUT); digitalWrite(5, LOW);

  fita.begin();
  fita.setBrightness(60);
  fita.show(); 
  
  cores[0] = fita.Color(255, 0, 0);   
  cores[1] = fita.Color(0, 255, 0);   
  cores[2] = fita.Color(0, 0, 255);   

  randomSeed(analogRead(34)); 
  
  Serial.println("\n==============================");
  Serial.println("   INVASAO ESP32 - MODO RGB");
  Serial.println("==============================");
}

void loop() {
  unsigned long agora = millis();

  // 1. LÓGICA DO BOTÃO
  static bool botaoUltimoEstado = LOW;
  static unsigned long ultimoTempoDebounce = 0;
  bool leitura = digitalRead(PIN_BOTAO);

  if (leitura != botaoUltimoEstado) {
    if (agora - ultimoTempoDebounce > 50) { 
      if (leitura == HIGH) { 
        if (tiroAtivo) {
          Serial.println("[AVISO] Aguarde o tiro atingir o alvo!");
        } 
        else if (estadoAtual == REPOUSO) {
          estadoAtual = SORTEANDO;
          contadorGiros = 0;
          Serial.println("\n[STATUS] Sorteando...");
        } 
        else if (estadoAtual == CARREGADO) {
          lancarTiro();
          estadoAtual = REPOUSO;
          Serial.print("[ATAQUE] Fogo: "); Serial.println(nomesCores[tipoTiroSetado]);
        }
      }
      ultimoTempoDebounce = agora;
      botaoUltimoEstado = leitura;
    }
  }

  // 2. PROCESSO DE SORTEIO
  if (estadoAtual == SORTEANDO) {
    // Usa a variável tempoSorteioBase para definir a velocidade
    if (agora - tempoUltimoGiro > (tempoSorteioBase + contadorGiros * 10)) {
      tempoUltimoGiro = agora;
      tipoTiroSetado = random(0, 3);
      mostrarNoRGB(tipoTiroSetado);
      contadorGiros++;
      Serial.print("."); 
      if (contadorGiros > 15) {
        estadoAtual = CARREGADO;
        Serial.println("\n[CARGA] " + nomesCores[tipoTiroSetado] + " pronta!");
      }
    }
  }

  // 3. SPAWN E MOVIMENTAÇÃO
  if (agora - tempoSpawn > intervaloSpawn) {
    tempoSpawn = agora;
    criarInimigo();
  }

  if (agora - tempoMovimento > (int)velocidadeJogo) {
    tempoMovimento = agora;
    for (int i = 0; i < MAX_INIMIGOS; i++) {
      if (inimigoAtivo[i]) {
        inimigoPos[i]--;
        if (inimigoPos[i] <= 0) gameOver();
      }
    }
  }

  // 4. LÓGICA DO TIRO
  if (tiroAtivo) {
    static unsigned long tempoPassoTiro = 0;
    if (agora - tempoPassoTiro > 20) { 
      tempoPassoTiro = agora;
      posTiro++;
      if (posTiro >= NUM_LEDS) {
        tiroAtivo = false;
        Serial.println("[TIRO] Errou: Saiu da tela.");
      } else {
        verificarColisao();
      }
    }
  }

  desenharFita();
}

void mostrarNoRGB(int tipo) {
  analogWrite(PIN_RGB_R, rgbValores[tipo][0]);
  analogWrite(PIN_RGB_G, rgbValores[tipo][1]);
  analogWrite(PIN_RGB_B, rgbValores[tipo][2]);
}

void desligarRGB() {
  analogWrite(PIN_RGB_R, 0);
  analogWrite(PIN_RGB_G, 0);
  analogWrite(PIN_RGB_B, 0);
}

void lancarTiro() {
  tiroAtivo = true;
  posTiro = 0;
  desligarRGB();
}

void verificarColisao() {
  for (int i = 0; i < MAX_INIMIGOS; i++) {
    if (inimigoAtivo[i]) {
      if (posTiro == inimigoPos[i]) { 
        if (tipoTiroSetado == inimigoTipo[i]) {
          inimigoAtivo[i] = false;
          tiroAtivo = false; 
          Serial.print("[SUCESSO] Alvo destruido: ");
          Serial.println(nomesCores[inimigoTipo[i]]);
        } else {
          tiroAtivo = false; 
          Serial.println("[ERRO] Cor incompativel! O tiro sumiu.");
        }
        break; 
      }
    }
  }
}

void criarInimigo() {
  int posUltimoInimigo = NUM_LEDS; 

  for (int i = 0; i < MAX_INIMIGOS; i++) {
    if (inimigoAtivo[i]) {
      if (inimigoPos[i] > posUltimoInimigo || posUltimoInimigo == NUM_LEDS) {
        posUltimoInimigo = inimigoPos[i];
      }
    }
  }

  if (posUltimoInimigo >= NUM_LEDS - 1 && posUltimoInimigo != NUM_LEDS) return;

  for (int i = 0; i < MAX_INIMIGOS; i++) {
    if (!inimigoAtivo[i]) {
      int novaCor;
      do {
        novaCor = random(0, 3);
      } while (novaCor == ultimaCorSorteada && repeticoesSeguidas >= 2);

      if (novaCor == ultimaCorSorteada) repeticoesSeguidas++;
      else { ultimaCorSorteada = novaCor; repeticoesSeguidas = 1; }

      inimigoAtivo[i] = true;
      inimigoTipo[i] = novaCor;
      
      if (posUltimoInimigo == NUM_LEDS) {
        inimigoPos[i] = NUM_LEDS - 1;
      } else {
        inimigoPos[i] = posUltimoInimigo + 1;
      }

      Serial.print("[SPAWN] Inimigo "); Serial.println(nomesCores[novaCor]);
      break;
    }
  }
}

void desenharFita() {
  fita.clear();
  for (int i = 0; i < MAX_INIMIGOS; i++) {
    if (inimigoAtivo[i]) {
      if (inimigoPos[i] < NUM_LEDS) {
        fita.setPixelColor(inimigoPos[i], cores[inimigoTipo[i]]);
      }
    }
  }
  if (tiroAtivo) {
    if (posTiro < NUM_LEDS) {
      fita.setPixelColor(posTiro, cores[tipoTiroSetado]);
    }
  }
  fita.show();
}

void gameOver() {
  Serial.println("\n!!! GAME OVER !!!");
  desligarRGB();
  estadoAtual = REPOUSO;
  for(int i=0; i<MAX_INIMIGOS; i++) inimigoAtivo[i] = false;
  fita.fill(fita.Color(255,0,0)); fita.show(); 
  delay(1500);
  fita.clear(); fita.show();
  tempoSpawn = millis();
}