#include <esp_now.h>
#include <WiFi.h>
#include <driver/ledc.h>  

int enableRightMotor = 22; 
int rightMotorPin1 = 4;  
int rightMotorPin2 = 5;  

int enableLeftMotor = 23;
int leftMotorPin1 = 18;  
int leftMotorPin2 = 19;  

#define MAX_MOTOR_SPEED 200

const int PWMFreq = 1000;
const int PWMResolution = 8;
const int rightMotorPWMSpeedChannel = 0;
const int leftMotorPWMSpeedChannel = 1;

#define SIGNAL_TIMEOUT 1000
unsigned long lastRecvTime = 0;

struct PacketData {
  byte xAxisValue;
  byte yAxisValue;
  byte switchPressed;
};
PacketData receiverData;

bool throttleAndSteeringMode = false;

ledc_timer_config_t ledc_timer;
ledc_channel_config_t ledc_right_motor_channel;
ledc_channel_config_t ledc_left_motor_channel;

void OnDataRecv(const esp_now_recv_info_t *recv_info, const uint8_t *incomingData, int len) {
  if (len == 0) return;

  memcpy(&receiverData, incomingData, sizeof(receiverData));

  Serial.print("Received from: ");
  for (int i = 0; i < 6; i++) {
    Serial.printf("%02X", recv_info->src_addr[i]);
    if (i < 5) Serial.print(":");
  }
  Serial.println();

  Serial.printf("X: %d, Y: %d, Switch: %d\n", receiverData.xAxisValue, receiverData.yAxisValue, receiverData.switchPressed);

  if (receiverData.switchPressed) {
    throttleAndSteeringMode = !throttleAndSteeringMode;
  }

  if (throttleAndSteeringMode) {
    throttleAndSteeringMovements();
  } else {
    simpleMovements();
  }

  lastRecvTime = millis();
}

void simpleMovements() {
  if (receiverData.yAxisValue <= 75) {
    rotateMotor(MAX_MOTOR_SPEED, MAX_MOTOR_SPEED);
  } else if (receiverData.yAxisValue >= 175) {
    rotateMotor(-MAX_MOTOR_SPEED, -MAX_MOTOR_SPEED);
  } else if (receiverData.xAxisValue >= 175) {
    rotateMotor(-MAX_MOTOR_SPEED, MAX_MOTOR_SPEED);
  } else if (receiverData.xAxisValue <= 75) {
    rotateMotor(MAX_MOTOR_SPEED, -MAX_MOTOR_SPEED);
  } else {
    rotateMotor(0, 0);
  }
}

void throttleAndSteeringMovements() {
  int throttle = map(receiverData.yAxisValue, 254, 0, -255, 255);
  int steering = map(receiverData.xAxisValue, 0, 254, -255, 255);
  int motorDirection = throttle < 0 ? -1 : 1;

  int rightMotorSpeed = constrain(abs(throttle) - steering, 0, 255);
  int leftMotorSpeed = constrain(abs(throttle) + steering, 0, 255);

  rotateMotor(rightMotorSpeed * motorDirection, leftMotorSpeed * motorDirection);
}

void rotateMotor(int rightMotorSpeed, int leftMotorSpeed) {

  if (rightMotorSpeed < 0) {
    digitalWrite(rightMotorPin1, LOW);
    digitalWrite(rightMotorPin2, HIGH);
  } else if (rightMotorSpeed > 0) {
    digitalWrite(rightMotorPin1, HIGH);
    digitalWrite(rightMotorPin2, LOW);
  } else {
    digitalWrite(rightMotorPin1, LOW);
    digitalWrite(rightMotorPin2, LOW);
  }

  if (leftMotorSpeed < 0) {
    digitalWrite(leftMotorPin1, LOW);
    digitalWrite(leftMotorPin2, HIGH);
  } else if (leftMotorSpeed > 0) {
    digitalWrite(leftMotorPin1, HIGH);
    digitalWrite(leftMotorPin2, LOW);
  } else {
    digitalWrite(leftMotorPin1, LOW);
    digitalWrite(leftMotorPin2, LOW);
  }

  
  ledc_set_duty(LEDC_HIGH_SPEED_MODE, (ledc_channel_t)rightMotorPWMSpeedChannel, abs(rightMotorSpeed));
  ledc_update_duty(LEDC_HIGH_SPEED_MODE, (ledc_channel_t)rightMotorPWMSpeedChannel);

  ledc_set_duty(LEDC_HIGH_SPEED_MODE, (ledc_channel_t)leftMotorPWMSpeedChannel, abs(leftMotorSpeed));
  ledc_update_duty(LEDC_HIGH_SPEED_MODE, (ledc_channel_t)leftMotorPWMSpeedChannel);
}

void setUpPinModes() {
  pinMode(enableRightMotor, OUTPUT);
  pinMode(rightMotorPin1, OUTPUT);
  pinMode(rightMotorPin2, OUTPUT);

  pinMode(enableLeftMotor, OUTPUT);
  pinMode(leftMotorPin1, OUTPUT);
  pinMode(leftMotorPin2, OUTPUT);

  ledc_timer.speed_mode = LEDC_HIGH_SPEED_MODE;
  ledc_timer.duty_resolution = (ledc_timer_bit_t)PWMResolution;
  ledc_timer.timer_num = LEDC_TIMER_0;
  ledc_timer.freq_hz = PWMFreq;
  ledc_timer.clk_cfg = LEDC_AUTO_CLK;
  ledc_timer_config(&ledc_timer);

  ledc_right_motor_channel.channel = (ledc_channel_t)rightMotorPWMSpeedChannel;
  ledc_right_motor_channel.duty = 0;
  ledc_right_motor_channel.gpio_num = enableRightMotor;
  ledc_right_motor_channel.speed_mode = LEDC_HIGH_SPEED_MODE;
  ledc_right_motor_channel.hpoint = 0;
  ledc_right_motor_channel.intr_type = LEDC_INTR_DISABLE;
  ledc_right_motor_channel.timer_sel = LEDC_TIMER_0;
  ledc_channel_config(&ledc_right_motor_channel);

  ledc_left_motor_channel.channel = (ledc_channel_t)leftMotorPWMSpeedChannel;
  ledc_left_motor_channel.duty = 0;
  ledc_left_motor_channel.gpio_num = enableLeftMotor;
  ledc_left_motor_channel.speed_mode = LEDC_HIGH_SPEED_MODE;
  ledc_left_motor_channel.hpoint = 0;
  ledc_left_motor_channel.intr_type = LEDC_INTR_DISABLE;
  ledc_left_motor_channel.timer_sel = LEDC_TIMER_0;
  ledc_channel_config(&ledc_left_motor_channel);

  rotateMotor(0, 0);
}

void setup() {
  Serial.begin(115200);
  setUpPinModes();

  WiFi.mode(WIFI_STA);

  if (esp_now_init() != ESP_OK) {
    Serial.println("Error initializing ESP-NOW");
    return;
  }
  esp_now_register_recv_cb(OnDataRecv);
}

void loop() {
  if (millis() - lastRecvTime > SIGNAL_TIMEOUT) {
    rotateMotor(0, 0);
  }
}
