#include <ESP32Servo.h>

#define PWM_SERVO 17
#define PWM_MIN 500
#define PWM_MAX 2500

#define ADC_1 34
#define ADC_2 35
#define ADC_3 32

Servo servoMotor;
int currPosMicroSec = PWM_MIN;

void setup() 
{
  Serial.begin(115200);
  ESP32PWM::allocateTimer(0); // Aloca este timer específico internamente para o PMW do servo motor

  servoMotor.setPeriodHertz(50);  // Seta o período padrão do PWM como 20 ms (1/50 Hz)
  servoMotor.attach(PWM_SERVO, PWM_MIN, PWM_MAX); // Atrela o GPIO 17 ao PWM do servo com seus níveis mínimos e máximos de tempo pra sinal alto (500us e 2500us, respectivamente)

  // Coloca os pinos que recebem o sinal dos sensores no modo de INPUT
  pinMode(ADC_1, INPUT);
  pinMode(ADC_2, INPUT);
  pinMode(ADC_3, INPUT);
}

void moveServo(int angle)
{
  const int step = 25;

  const int microSec = map(angle, 0 ,180, PWM_MIN, PWM_MAX);
  if(microSec > currPosMicroSec)
  {
    while(currPosMicroSec < microSec)
    {
      currPosMicroSec += step;
      servoMotor.write(currPosMicroSec);
      delay(50);
    }
  }
  else
  {
    while(currPosMicroSec > microSec)
    {
      currPosMicroSec -= step;
      servoMotor.write(currPosMicroSec);
      delay(50);
    }
  }
}

void loop() {

  moveServo(0);
  moveServo(180);
}
