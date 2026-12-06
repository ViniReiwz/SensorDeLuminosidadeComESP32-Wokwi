// Projeto Final SEL0614 - Aplicação de Microprocessadores (2026)
//  Seguidor de luz para placa solar

// Alunos =====================================================

// Vinicius Reis Gonçalves - n°USP: 15491921
// Suellen Teodorico dos Santos Silva - n°USP: 15489275
// Pedro Avelar Machado - n°USP: 15497396

// ============================================================

#include <ESP32Servo.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <stdlib.h>

#define VCC 5.0 // ALimentação dos componentes em 5.0 V

#define PWM_SERVO 17  // Pino de PWM do servo
#define PWM_MIN 500 // Pulso mínimo do PWM é de 500us
#define PWM_MAX 2500  // Pulso máximo do PWM é de 2500us

// Sensores ===================================================

// Respectivas pinagens do sensores
#define ADC_1 34
#define ADC_2 35 
#define ADC_3 32

// Posição (em ângulos) de cada sensor em relação ao eixo do servomotor
#define SENSOR1_POS 66
#define SENSOR2_POS 25
#define SENSOR3_POS 156
// ============================================================

// Display OLED ===============================================
#define OLED_WIDTH 128  // Largura em pixels
#define OLED_HEIGHT 64  // Altura em pixels
#define SDA_PIN 21      // Pino de entrada dos dados
#define SCL_PIN 22      // Pino de clock
// ============================================================

#define BTN_PIN 5 // Pino do botão de interrupção

Servo servoMotor; // Variável do servomotor
volatile int currPosMicroSec = map(90, 0, 180, PWM_MIN, PWM_MAX); // Posição atual do servo otor (em micorssegundos de pulso do PWM)

volatile int sensorMeasures[3]; // Variável que armazena as medições ADC dos 3 fotosensores

volatile bool goToDefault = true; // Flag para interrupção do botão

Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1); // Variável do display

/**
 * Função que lê a saída de cada um dos fotossensores e armazena em sensorMeasures
 */
void readSensors()
{
  sensorMeasures[0] = analogRead(ADC_1);
  sensorMeasures[1] = analogRead(ADC_2);
  sensorMeasures[2] = analogRead(ADC_3);
}

/**
 * Pega uma medida do fotosensor e a converte da medida ADC (0 a 4095) para lux (unidade de 
 * intensidade luminosa), através da conversão especificada na documentação do sensor.
 * 
 * param: int sensorMeas ->> Medida a ser cconvertida
 * 
 * return: float ->> Valor em lux
 */
float convertToLux(int sensorMeas)
{
  const float FIX_RES = 10000.0; // Valor da resistência fixa anterior à LDR do sensor de luz

  const float GAMMA = 0.7;  // Parâmetro do sensor
  const float RL10 = 50.0;  // LDR quando a luminosidade é 10.

  float voltage = sensorMeas * VCC / 4095.0;  // Conversão para volts

  // Cálculo da LDR atual e conversão dos Volts para Lux
  float LDR = 2000 * voltage / (1 - voltage / VCC);
  float lux = pow(RL10 * 1e3 * pow(10, GAMMA) / LDR, (1 / GAMMA));

  return lux;
}

/**
 * Exibe, para cada sensor, sua medição de lux atual.
 */
void displaySensorData()
{
  for(int i = 0; i < 3; i++)
  {
    display.setCursor(0, 16 * i); // Posiciona o cursor corretamente na tela, para evitar sobreposição de texto

    char texto[32];
    
    float lux = convertToLux(sensorMeasures[i]); // Converte a medida daquele sensor para lux

    snprintf(texto, sizeof(texto), "Sensor %i: %.4f", i + 1, lux);
    display.print(texto); // Grava o texto no display
  }
}

/**
 * Exibe o ângulo atual do servomotor
 */
void displayServoAngle()
{
  display.setCursor(0, 48);
  int angle = map(currPosMicroSec, PWM_MIN, PWM_MAX, 0 ,180); // Converte de microssegundos do pulso para ângulo a posição atual do servomotor
  
  char texto[32];
  
  snprintf(texto, sizeof(texto), "Servo: %i graus", angle);
  display.print(texto);
}

/**
 * Exibe todos os dados necessários (medições de sensor e ângulo do servomotor)
 */
void displayData()
{
  display.clearDisplay(); // Limpa a tela de informações anteriores
  display.setTextSize(1);

  displaySensorData();  // Dados dos sensores
  displayServoAngle();  // Ângulo do servomotor

  display.display();    // Exibe tudo
}

/**
 * Task responsável porler e exibir os dados necessários no display OLED
 * Roda em paralelo à task principal (loop)
 * 
 * param: void* param ->> inutilizado, apenas para manter sintaxe da task
 */
void displayTask(void * param)
{
  while(true)
  {
    readSensors();  // Lê os sensores
    displayData();  // Exibe os dados

    vTaskDelay(pdMS_TO_TICKS(100)); // Roda a cada 100ms
  }
}

/**
 * Calcula o melhor ânglo de posicionamento do servomotor (ou seja, o ângulo com maior 
 * incidência de luz).
 * 
 * return int ->> Ângulo de maior incidência luminosa
 */
int calculateBestAngle()
{
  float invVoltage[3];
  float total = 0.0;

  // Reupera o valor inverso de cada voltagem fornecida pelos sensores (quanto menos Volts, maior a luminosidade), e os soma para obter a contribuição total de cada um.
  for(int i =0; i < 3; i++)
  {
    invVoltage[i] = 1/(sensorMeasures[i] * VCC / 4095.0);
    total += invVoltage[i];
  }

  // Para cada sensor, afere quano este contribui para o total de volts inverso (sabendo assim, quantos % de luminosidade cada um possui em relação ao total)
  float contributed[3];
  for(int i = 0; i < 3; i++)
  {
    contributed[i] = invVoltage[i]/total;
  }

  // Assim, multiplica a contribuição de cada sensor pela sua posição, ajustando o ângulo para o 'meio-termo' com maior incidência de luz
  int bestAngle = (contributed[0] * SENSOR1_POS) + (contributed[1] * SENSOR2_POS) + (contributed[2] * SENSOR3_POS);

  return bestAngle;
}

/**
 * Moviemnta o servomotor para um dado ângulo
 * 
 * param: int angle ->> Ângulo desejado para se mover
 */
void moveServo(int angle)
{
  const int step = 25;  // O passo é de 25us no pulso

  const int microSec = map(angle, 0 ,180, PWM_MIN, PWM_MAX);  // Transforma de ângulo para micorssegundo no pulso (maior precisão e suavidade no movimento)
  
  while(currPosMicroSec != microSec) // Movimenta o servo (incrementando em microssegundos)
  {
    if(currPosMicroSec < microSec){ currPosMicroSec = min(currPosMicroSec + step, microSec); }
    else{ currPosMicroSec = max(currPosMicroSec - step, microSec); }

    servoMotor.writeMicroseconds(currPosMicroSec);
    delay(25);
  }
}

/**
 * Interrupção que coloca a flag true ao apertar o botão
 */
void IRAM_ATTR irDefaultPos()
{
  goToDefault = true;
}

/**
 * Inicializa a placa e os componentes
 */
void setup() 
{
  Serial.begin(115200);

  Wire.begin(SDA_PIN, SCL_PIN); // Atribui a comunicação entre a ESP32 e o OLED aos pinos especificados
  display.begin(SSD1306_SWITCHCAPVCC, 0x3C); // Inicializa o display com endereço 0x3C
  display.setTextColor(SSD1306_WHITE); // Cor do texto branca

  ESP32PWM::allocateTimer(0); // Aloca este timer específico internamente para o PMW do servo motor

  servoMotor.setPeriodHertz(50);  // Seta o período padrão do PWM como 20 ms (1/50 Hz)
  servoMotor.attach(PWM_SERVO, PWM_MIN, PWM_MAX); // Atrela o GPIO 17 ao PWM do servo com seus níveis mínimos e máximos de tempo pra sinal alto (500us e 2500us, respectivamente)

  // Coloca os pinos que recebem o sinal dos sensores no modo de INPUT
  pinMode(ADC_1, INPUT);
  pinMode(ADC_2, INPUT);
  pinMode(ADC_3, INPUT);

  pinMode(BTN_PIN, INPUT); // Pino da interrupção

  xTaskCreatePinnedToCore(displayTask, "Display Data", 4096, NULL, 1, NULL, 0); // Cria atask de ler os dados do sensor e exibí-los no OLED

  attachInterrupt(digitalPinToInterrupt(BTN_PIN), irDefaultPos, RISING); // Cria a interrupção
}

/**
 * Loop principal
 */
void loop() 
{
  if(goToDefault) // Caso o botão seja pressionado, move o servo para o ângulo de 90° e aguarda 2 segundos
  {
    moveServo(90);
    delay(2000);
    goToDefault = false;
  }

  // Calcula, a partir dos dados do sensor, o ângulo de maior incidência de luz e movimenta o servo até ele
  int bestAngle = calculateBestAngle();
  moveServo(bestAngle);
}