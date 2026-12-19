#include <WiFi.h>
#include "secrets.h"
#include <ArduinoWebsockets.h>

using namespace websockets;
WebsocketsClient client;

const char* serverIP = "10.0.0.78";
const uint16_t port = 8765;

void setup() {
  // put your setup code here, to run once:
  Serial.begin(9600);
  Serial.print("Connecting to WiFi...");
  for (int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++) {
    Serial.print(".");
    delay(1000);
  }

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("\nWifi connection failed");
  }

  bool connected = client.connect(serverIP, port, "/");
  if (connected) {
    Serial.println("Websocket server connection successful");
    client.send("Hello server!");
  } else {
    Serial.println("Websocket server connection failed");
  }
}

void loop() {
  // put your main code here, to run repeatedly:
}
