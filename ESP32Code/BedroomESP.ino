#include <WiFi.h>
#include "secrets.h"
#include <ArduinoWebsockets.h>

using namespace websockets;
WebsocketsClient client;

const char* serverIP = "10.0.0.228";
const uint16_t port = 8765;
bool disconnected;
unsigned long time1 = millis();

void reconnectWS() {
  bool connected = client.connect(serverIP, port, "/Bedroom");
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

  bool connected = client.connect(serverIP, port, "/Bedroom");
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
    Serial.println(client.available());
    Serial.println(WiFi.status());
    Serial.println("disconnected = " + disconnected);
    Serial.println(millis());
  }

  if(disconnected == true){
    Serial.println("Websocket connection dropped.");
    reconnectWS();
  }
}
