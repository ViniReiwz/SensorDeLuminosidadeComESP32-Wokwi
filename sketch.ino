#include <ESP32Servo.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Wire.h>
#include <stdlib.h>

#define VCC 5.0

#define PWM_SERVO 17
#define PWM_MIN 500
#define PWM_MAX 2500

// Pinos de entrada dos dados dos sensores ====================
#define ADC_1 34
#define ADC_2 35
#define ADC_3 32

#define SENSOR1_POS 66
#define SENSOR2_POS 25
#define SENSOR3_POS 156
// ============================================================

// Constantes do display OLED =================================
#define OLED_WIDTH 128  // Largura em pixels
#define OLED_HEIGHT 64  // Altura em pixels
#define SDA_PIN 21      // Pino de entrada dos dados
#define SCL_PIN 22      // Pino de clock
// ============================================================

#define BTN_PIN 5

Servo servoMotor;
volatile int currPosMicroSec = map(90, 0, 180, PWM_MIN, PWM_MAX);
volatile int sensorMeasures[3];
volatile bool goToDefault = true;

Adafruit_SSD1306 display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);

void readSensors()
{
  sensorMeasures[0] = analogRead(ADC_1);
  sensorMeasures[1] = analogRead(ADC_2);
  sensorMeasures[2] = analogRead(ADC_3);
}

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

void displaySensorData()
{
  for(int i = 0; i < 3; i++)
  {
    display.setCursor(0, 16 * i);

    char texto[32];
    
    float lux = convertToLux(sensorMeasures[i]);

    snprintf(texto, sizeof(texto), "Sensor %i: %.4f", i + 1, lux);
    display.print(texto);
  }
}

void displayServoAngle()
{
  display.setCursor(0, 48);
  int angle = map(currPosMicroSec, PWM_MIN, PWM_MAX, 0 ,180); // Converte de microssegundos do pulso para ângulo a posição atual do servomotor
  
  char texto[32];
  
  snprintf(texto, sizeof(texto), "Servo: %i graus", angle);
  display.print(texto);
}

void displayData()
{
  display.clearDisplay();
  display.setTextSize(1);

  displaySensorData();
  displayServoAngle();

  display.display();
}

void displayTask(void * param)
{
  while(true)
  {
    readSensors();
    displayData();

    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

int calculateBestAngle()
{
  float invVoltage[3];
  float total = 0.0;
  for(int i =0; i < 3; i++)
  {
    invVoltage[i] = 1/(sensorMeasures[i] * VCC / 4095.0);
    total += invVoltage[i];
  }

  float contributed[3];
  for(int i = 0; i < 3; i++)
  {
    contributed[i] = invVoltage[i]/total;
  }

  int bestAngle = (contributed[0] * SENSOR1_POS) + (contributed[1] * SENSOR2_POS) + (contributed[2] * SENSOR3_POS);

  return bestAngle;
}

void moveServo(int angle)
{
  const int step = 25;

  const int microSec = map(angle, 0 ,180, PWM_MIN, PWM_MAX);
  
  while(currPosMicroSec != microSec)
  {
    if(currPosMicroSec < microSec){ currPosMicroSec = min(currPosMicroSec + step, microSec); }
    else{ currPosMicroSec = max(currPosMicroSec - step, microSec); }

    servoMotor.writeMicroseconds(currPosMicroSec);
    delay(25);
  }
}

void IRAM_ATTR irDefaultPos()
{
  goToDefault = true;
}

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

  pinMode(BTN_PIN, INPUT);

  xTaskCreatePinnedToCore(displayTask, "Display Data", 4096, NULL, 1, NULL, 0);
  attachInterrupt(digitalPinToInterrupt(BTN_PIN), irDefaultPos, RISING);
}

void loop() 
{
  if(goToDefault)
  {
    moveServo(90);
    delay(2000);
    goToDefault = false;
  }

  int bestAngle = calculateBestAngle();
  moveServo(bestAngle);
}