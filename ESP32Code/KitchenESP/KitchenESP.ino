#include <WiFi.h>
#include "secrets.h"
#include <ArduinoWebsockets.h>
#include <ESP_I2S.h>

using namespace websockets;
WebsocketsClient client;
I2SClass i2s;

const char* serverIP = "10.0.0.228";
const uint16_t port = 8765;
bool disconnected;
unsigned long time1 = millis();
#define CHUNK_BYTES 1024
uint8_t chunk[CHUNK_BYTES];

#define I2S_WS 25
#define I2S_SD 32
#define I2S_SCK 33

void reconnectWS() {
  bool connected = client.connect(serverIP, port, "/Kitchen");
  if (connected) {
    Serial.println("Websocket server reconnection successful");
    client.send("Hello server!");
    disconnected = false;
  } else {
    Serial.println("Websocket server connection failed");
  }
}

void reconnectWiFi(){
  WiFi.begin(ssid, password);
  Serial.print("connection dropped. Reconnecting to WiFi...");
  for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) {
    Serial.print(".");
    delay(1000);
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nWifi connection failed");
  } else {
    Serial.println("Connected on " + WiFi.localIP().toString());
  }
}

void onEventsCB(WebsocketsEvent event, String data){
  if(event == WebsocketsEvent::ConnectionOpened){
    Serial.println("Connection opened");
  } else if(event == WebsocketsEvent::ConnectionClosed){
    Serial.println("Websocket connection failed. Attempting to reconnect");
    disconnected = true;
  } else if(event == WebsocketsEvent::GotPong){
    Serial.println("Recieved pong");
  }
}

void setup() {
  // put your setup code here, to run once:
  Serial.begin(9600);
  i2s.setPins(I2S_SCK, I2S_WS, -1, I2S_SD);

  if(!i2s.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)){
    Serial.println("Failed to initialize i2s");
    while(1);
  }

  Serial.println("I2S initialized");

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi...");
  for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) {
    Serial.print(".");
    delay(1000);
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nWifi connection failed");
  } else {
    Serial.println("Connected on " + WiFi.localIP().toString());
  }

  client.onEvent(onEventsCB);

  bool connected = client.connect(serverIP, port, "/Kitchen");
  if (connected) {
    Serial.println("Websocket server connection successful");
    client.send("Hello server!");
  } else {
    Serial.println("Websocket server connection failed");
  }
}

void loop() {
  // put your main code here, to run repeatedly:
  client.poll();

  if(WiFi.status() != WL_CONNECTED){
    reconnectWiFi();
  }

  if(millis() - time1 >= 100){
    time1 = millis();
    client.available(true);
  }

  if(disconnected == true){
    Serial.println("Websocket connection dropped.");
    reconnectWS();
  }

  size_t n = i2s.readBytes((char*)chunk, CHUNK_BYTES);
  if(n == 0){
    Serial.println("I2S read error");
  }

  client.sendBinary((char*)chunk, n);
}
