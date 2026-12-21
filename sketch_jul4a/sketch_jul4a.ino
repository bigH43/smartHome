#include <ArduinoWebsockets.h>
#include <WiFi.h>
#include "driver/i2s.h"
#include "secrets.h"

#include <Adafruit_GFX.h>    
#include <Adafruit_ST7789.h> 
#include <SPI.h>
#include <U8g2_for_Adafruit_GFX.h> 

#define TFT_MOSI 23  // Connected to display SDA
#define TFT_SCLK 18  // Connected to display SCL
#define TFT_CS    5  // Connected to display CS
#define TFT_DC    2  // Connected to display DC
#define TFT_RST   4  // Connected to display RES
#define TFT_BLK  15  // Backlight Control pin

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_RST);
U8G2_FOR_ADAFRUIT_GFX u8f; // Oliver's bridge object

#define I2S_WS 25
#define I2S_SD 32
#define I2S_SCK 33

const i2s_port_t I2S_PORT = I2S_NUM_0;
const int BUFFER_SIZE = 512;
const char* serverIP = "10.0.0.228";
const uint16_t port  = 8765;
char audioBuffer[BUFFER_SIZE * 2];

using namespace websockets;
WebsocketsClient client;

void setupI2S() {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate = 16000,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = I2S_COMM_FORMAT_STAND_I2S,
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 64,
    .use_apll = false
  };

  i2s_driver_install(I2S_PORT, &i2s_config, 0, NULL);

  i2s_pin_config_t pin_config = {
    .bck_io_num = I2S_SCK,
    .ws_io_num = I2S_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num = I2S_SD
  };

  i2s_set_pin(I2S_PORT, &pin_config);
}  

void displayTranslation(String text) {
  tft.fillScreen(ST77XX_BLACK); 
  u8f.setCursor(10, 40); 
  u8f.print(text);       
}

void setup() {
  Serial.begin(115200);
  delay(1000); 
  Serial.println("\n--- Booting ESP32 Translator System ---");

  pinMode(TFT_BLK, OUTPUT);
  digitalWrite(TFT_BLK, HIGH); 

  SPI.begin(TFT_SCLK, -1, TFT_MOSI, TFT_CS);

  tft.init(240, 240); 
  tft.setRotation(1);           
  
  u8f.begin(tft);                            
  u8f.setFontMode(1);                        
  u8f.setFont(u8g2_font_wqy16_t_gb2312b);    
  u8f.setForegroundColor(ST77XX_YELLOW);     
  
  tft.fillScreen(ST77XX_BLACK);
  u8f.setCursor(10, 40);
  u8f.print("Connecting WiFi...");

  WiFi.begin(ssid, password);
  for(int i = 0; i < 20 && WiFi.status() != WL_CONNECTED; i++){
    Serial.print(".");
    delay(1000);
  }

  if(WiFi.status() != WL_CONNECTED){
    Serial.println("\nWiFi Connection Failed!");
    tft.fillScreen(ST77XX_BLACK);
    u8f.setForegroundColor(ST77XX_RED);
    u8f.setCursor(10, 40);
    u8f.print("WiFi Failed");
    return;
  }

  Serial.println("\nConnected to Wifi, Connecting to server...");
  tft.fillScreen(ST77XX_BLACK);
  u8f.setForegroundColor(ST77XX_YELLOW);
  u8f.setCursor(10, 40);
  u8f.print("Connecting Server...");

  bool connected = client.connect(serverIP, port, "/");
  if(connected){
    Serial.println("WebSocket Connected Successfully!");
    tft.fillScreen(ST77XX_BLACK);
    u8f.setForegroundColor(ST77XX_GREEN);
    u8f.setCursor(10, 40);
    u8f.print("System Ready!");
    client.send("Hello Server");
  } else{
    Serial.println("WebSocket Connection Failed!");
    tft.fillScreen(ST77XX_BLACK);
    u8f.setForegroundColor(ST77XX_RED);
    u8f.setCursor(10, 40);
    u8f.print("Server Error");
  }

  u8f.setForegroundColor(ST77XX_WHITE);

  client.onMessage([&](WebsocketsMessage message){
    Serial.print("Got Message: ");
    Serial.println(message.data());
    displayTranslation(message.data());
  });

  setupI2S();
  Serial.println("I2S Microphone Initialized without conflicts.");
}

void loop() {
  if(client.available()){
    client.poll(); 
  } else {
    delay(100);
    return;
  }

  size_t bytesRead = 0;
  
  esp_err_t result = i2s_read(
    I2S_PORT, 
    &audioBuffer, 
    sizeof(audioBuffer), 
    &bytesRead, 
    0 // 0 ticks timeout
  );

  if(result == ESP_OK && bytesRead > 0 && bytesRead <= sizeof(audioBuffer)){
    client.sendBinary(audioBuffer, bytesRead);
  }
  
  delayMicroseconds(50); 
}