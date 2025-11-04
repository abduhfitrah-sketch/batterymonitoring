#include <ArduinoJson.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <LiquidCrystal_I2C.h>
#include <ModbusMasterPzem017.h>
#include <Arduino.h>

///PZEM////
  static uint8_t pzemSlaveAddr = 0x01; //PZem Address
    static uint16_t NewshuntAddr = 0x0000;// Declare your external shunt value. Default is 100A, replace to "0x0001" if using 50A shunt, 0x0002 is for 200A, 0x0003 is for 300A
      ModbusMaster node;
        float PZEMVoltage =0;

////Arus////
const int ArusPin = 33;
int Value_arus = 0;
float ampere;
const float m = 0.01741922;
const float b = -14.54;

/// Waterlevel ///
int liquidlevel= 0;
const int levelPin = 5;

/// SUHU /////
#define TMPPin 35
#define FILTER_LEN 10
#define TMPPin1 34
#define FILTER_LEN1 10
uint32_t TMPBuffer[FILTER_LEN] = { 0 };
uint16_t TMPraw = 0, TMPFiltered = 0, indeX = 0;
uint32_t TMPBuffer1[FILTER_LEN1] = { 0 };
uint16_t TMPraw1 = 0, TMPFiltered1 = 0, indeX1 = 0;
float R1 = 10000, R3 = 10000;
float logRT1, logRT2, RT1, RT2, t1, t2;
float c1 = 1.176387743e-03, c2 = 2.263104227e-04, c3 = 1.193276475e-07;
float c4 = 1.176387743e-03, c5 = 2.263104227e-04, c6 = 1.193276475e-07;
double averageTemperature;

/// Server ////
const char* topic_pub = "DC_MONITORING/GI_AA/ID_01";
const char* mqtt_server = "0.0.0.0";

////Library////
LiquidCrystal_I2C lcd(0x27, 20, 4);
WiFiClient espClient;
PubSubClient client(espClient);

void reconnect() {
  // Loop wifi sampai tersambung
  while (!client.connected())
  {
    Serial.print("Attempting MQTT connection...");
    String clientId = "ESP8266Client-";
    clientId += String(random(0xffff), HEX);
    if (client.connect(clientId.c_str()))
    {
      Serial.println("connected");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      delay(3000);
    }
  }
}

void set_wifi(){
  WiFi.begin("ssidwifi", "passwordwifi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connected");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
  client.setServer(mqtt_server, 1883);
}

void setup() {
  pinMode(ArusPin, INPUT);
  pinMode(levelPin, INPUT);
  lcd.begin();
  lcd.setCursor(0, 0);
  lcd.print(" Monitoring Baterai");
  set_wifi();
  Serial.begin(115200);
    Serial2.begin(9600,SERIAL_8N2, 16, 17);
      setShunt(pzemSlaveAddr);
        node.begin(pzemSlaveAddr, Serial2);
          delay(1000);
}

void loop() {
////PZEMM/////
  uint8_t result;
    result = node.readInputRegisters(0x0000, 6);
      if (result == node.ku8MBSuccess) {
        uint32_t tempdouble = 0x00000000;
          PZEMVoltage = node.getResponseBuffer(0x0000) / 100.0;
          Serial.println("PZEM conncented");
      } else { 
        Serial.println("PZEM not connected");
      }
/////ARUS/////

  Value_arus = analogRead(ArusPin);
  float voltage = Value_arus * (3.3 / 4095.0);
  ampere = (m * voltage) + b;
  if (ampere< 0) {
    ampere = 0;
  }
  
///Water Level ///
liquidlevel = digitalRead(levelPin);

// SUHU ////
  TMPraw = analogRead(TMPPin);
  TMPFiltered = movingAverage(TMPraw);
  TMPraw1 = analogRead(TMPPin1);
  TMPFiltered1 = movingAverage1(TMPraw1);
  RT1 = R1 * (4096.0 / (float)TMPFiltered - 1.0);
  RT2 = R3 * (4096.0 / (float)TMPFiltered1 - 1.0);
  logRT1 = log(RT1);
  logRT2 = log(RT2);
  t1 = (1.0 / (c1 + c2*logRT1 + c3*logRT1*logRT1*logRT1));
  t2 = (1.0 / (c4 + c5*logRT2 + c6*logRT2*logRT2*logRT2));
  t1 = t1 - 273.15;
  t2 = t2 - 273.15;
  averageTemperature = (t1 + t2) / 2;

///WiFi///
  if (!client.connected()) {
    reconnect();
  }
  client.loop();


//MQTT///
  StaticJsonBuffer<300> JSONbuffer;
  JsonObject& JSONencoder = JSONbuffer.createObject();
  JSONencoder["Tegangan"] = PZEMVoltage;
  JSONencoder["arus"] = ampere;
  JSONencoder["suhu"] = averageTemperature;
  JSONencoder["Jarak"] = liquidlevel;

  char JSONmessageBuffer[100];
  JSONencoder.printTo(JSONmessageBuffer, sizeof(JSONmessageBuffer));
  Serial.println("Sending message to MQTT topic..");
  Serial.println(JSONmessageBuffer);
  JSONencoder.printTo(JSONmessageBuffer, sizeof(JSONmessageBuffer));
  if (client.publish(topic_pub, JSONmessageBuffer) == true) {
    Serial.println("Success sending message");
  } else {
    Serial.println("Error sending message");
  }
  Serial.println("-------------");


/// Penampilan LCD ////
lcd.setCursor(0, 1); lcd.print("V:"); lcd.print(PZEMVoltage); lcd.print(" V");
lcd.setCursor(0, 2); lcd.print("I:"); lcd.print(ampere); lcd.print(" A");
lcd.setCursor(0, 3); lcd.print("T:"); lcd.print(averageTemperature, 1); lcd.print(" C ");
lcd.setCursor(13, 2); lcd.print("   ");
    if (liquidlevel == 0) {
      lcd.setCursor(10, 1);
      lcd.print("Elektrolit:");
      lcd.setCursor(13, 2);
      lcd.print("LOW ");
    } else {
      lcd.setCursor(10, 1);
      lcd.print("Elektrolit:");
      lcd.setCursor(13, 2);
      lcd.print("HIGH");
    }
delay(500);
} //Loop Ends

void setShunt(uint8_t slaveAddr) {
  static uint8_t SlaveParameter = 0x06;                                                             /* Write command code to PZEM */
  static uint16_t registerAddress = 0x0003;                                                         /* change shunt register address command code */
  
  uint16_t u16CRC = 0xFFFF;                                                                         /* declare CRC check 16 bits*/
  u16CRC = crc16_update(u16CRC, slaveAddr);                                                         // Calculate the crc16 over the 6bytes to be send
  u16CRC = crc16_update(u16CRC, SlaveParameter);
  u16CRC = crc16_update(u16CRC, highByte(registerAddress));
  u16CRC = crc16_update(u16CRC, lowByte(registerAddress));
  u16CRC = crc16_update(u16CRC, highByte(NewshuntAddr));
  u16CRC = crc16_update(u16CRC, lowByte(NewshuntAddr));
      
  Serial.println("Change shunt address");
  Serial2.write(slaveAddr); //these whole process code sequence refer to manual
  Serial2.write(SlaveParameter);
  Serial2.write(highByte(registerAddress));
  Serial2.write(lowByte(registerAddress));
  Serial2.write(highByte(NewshuntAddr));
  Serial2.write(lowByte(NewshuntAddr));
  Serial2.write(lowByte(u16CRC));
  Serial2.write(highByte(u16CRC));
    delay(10); delay(100);
    while (Serial2.available()) {
      Serial.print(char(Serial2.read()), HEX); //Prints the response and display on Serial Monitor (Serial)
      Serial.print(" ");
   }
} //setShunt Ends

//moving average
uint32_t movingAverage(int rawData) {
  uint32_t sum = 0;
  TMPBuffer[indeX++] = rawData;
  if (indeX == FILTER_LEN) indeX = 0;
  for (uint8_t i = 0; i < FILTER_LEN; i++) {
    sum += TMPBuffer[i];
  }
  return (sum / FILTER_LEN);
}

//moving average
uint32_t movingAverage1(int rawData1) {
  uint32_t sum1 = 0;
  TMPBuffer1[indeX1++] = rawData1;
  if (indeX1 == FILTER_LEN1) indeX1 = 0;
  for (uint8_t j = 0; j < FILTER_LEN1; j++) {
    sum1 += TMPBuffer1[j];
  }
  return (sum1 / FILTER_LEN1);
}
