#include <TFT_eSPI.h>
#include <U8g2_for_TFT_eSPI.h>
#include <SPIFFS.h>
#include <driver/i2s.h>

#define I2S_LRCLK     2
#define I2S_BCLK      1
#define I2S_DOUT      0

#define KEY_PIN       10

#define MAX_WORDS 50

String wordList[MAX_WORDS];
String meanList[MAX_WORDS];
int count = 0;
int idx = 0;
bool showMean = false;
bool isPlaying = false;

TFT_eSPI tft = TFT_eSPI();
U8g2_for_TFT_eSPI u8g2;

bool loadWordList() {
  if (!SPIFFS.exists("/wordlist.json")) {
    Serial.println("wordlist.json not found!");
    return false;
  }
  
  fs::File file = SPIFFS.open("/wordlist.json", "r");
  if (!file) {
    Serial.println("Failed to open wordlist.json");
    return false;
  }
  
  String content = file.readString();
  file.close();
  
  count = 0;
  int pos = 0;
  
  while (count < MAX_WORDS) {
    int wordStart = content.indexOf("\"word\":", pos);
    if (wordStart == -1) break;
    
    int wordValueStart = content.indexOf("\"", wordStart + 7) + 1;
    int wordValueEnd = content.indexOf("\"", wordValueStart);
    wordList[count] = content.substring(wordValueStart, wordValueEnd);
    
    int meanStart = content.indexOf("\"mean\":", wordValueEnd);
    if (meanStart == -1) break;
    
    int meanValueStart = content.indexOf("\"", meanStart + 7) + 1;
    int meanValueEnd = content.indexOf("\"", meanValueStart);
    meanList[count] = content.substring(meanValueStart, meanValueEnd);
    
    count++;
    pos = meanValueEnd;
  }
  
  Serial.printf("Loaded %d words from wordlist.json\n", count);
  return count > 0;
}

void showWord();
void playWAV(const char* filename);
void listFiles();
void initI2S();

void initI2S(uint32_t sample_rate) {
  i2s_config_t i2s_config = {
    .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX),
    .sample_rate = sample_rate,
    .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT,
    .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_STAND_I2S),
    .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count = 8,
    .dma_buf_len = 512,
    .use_apll = false,
    .tx_desc_auto_clear = true,
    .fixed_mclk = 0
  };

  i2s_pin_config_t pin_config = {
    .mck_io_num = I2S_PIN_NO_CHANGE,
    .bck_io_num = I2S_BCLK,
    .ws_io_num = I2S_LRCLK,
    .data_out_num = I2S_DOUT,
    .data_in_num = I2S_PIN_NO_CHANGE
  };

  esp_err_t err = i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  if (err != ESP_OK) {
    Serial.printf("I2S driver install failed: %d\n", err);
    return;
  }
  
  err = i2s_set_pin(I2S_NUM_0, &pin_config);
  if (err != ESP_OK) {
    Serial.printf("I2S set pin failed: %d\n", err);
    return;
  }
  
  Serial.printf("I2S configured: sample_rate=%lu, BCLK=GPIO%d, LRCLK=GPIO%d, DOUT=GPIO%d\n", 
                sample_rate, I2S_BCLK, I2S_LRCLK, I2S_DOUT);
}

void showWord() {
  tft.fillScreen(TFT_BLACK);
  
  // 显示英文单词（放大）
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setTextDatum(MC_DATUM);
  tft.setTextSize(3);
  tft.drawString(wordList[idx], tft.width()/2, 60);
  
  // 显示中文释义
  u8g2.setFontMode(1);
  u8g2.setFontDirection(0);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  
  if (showMean) {
    u8g2.setForegroundColor(TFT_YELLOW);
    int16_t text_width = u8g2.getUTF8Width(meanList[idx].c_str());
    u8g2.setCursor((tft.width() - text_width) / 2, 140);
    u8g2.print(meanList[idx]);
  } else {
    tft.setTextSize(2);
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(40, 160);
    tft.print("Press for meaning");
  }
  
  u8g2.setForegroundColor(TFT_DARKGREY);
  u8g2.setCursor(20, 220);
  u8g2.printf("%d / %d", idx + 1, count);
  
  tft.drawFastHLine(10, 90, 260, TFT_DARKGREY);
}

void playWAV(const char* filename) {
  String filepath = String("/") + String(filename) + String(".wav");
  if (!SPIFFS.exists(filepath)) {
    Serial.println("File not found: " + filepath);
    return;
  }
  
  fs::File file = SPIFFS.open(filepath, "r");
  if (!file) {
    Serial.println("Failed to open file");
    return;
  }
  
  uint8_t header[44];
  file.read(header, 44);
  
  uint32_t sample_rate = header[24] | (header[25] << 8) | (header[26] << 16) | (header[27] << 24);
  uint16_t num_channels = header[22] | (header[23] << 8);
  uint16_t bits_per_sample = header[34] | (header[35] << 8);
  uint32_t file_size = file.size();
  uint32_t audio_data_size = file_size - 44;
  
  // 清空 DMA 缓冲区
  i2s_zero_dma_buffer(I2S_NUM_0);
  
  // 预热：多次写入小块静音，让 MAX98357A 稳定
  int16_t zero[256] = {0};
  size_t bw = 0;
  for (int i = 0; i < 10; i++) {
    i2s_write(I2S_NUM_0, zero, sizeof(zero), &bw, portMAX_DELAY);
  }
  
  isPlaying = true;
  
  if (num_channels == 1) {
    const int BUFFER_SAMPLES = 256;
    int16_t mono_buffer[BUFFER_SAMPLES];
    int16_t stereo_buffer[BUFFER_SAMPLES * 2];
    
    // 音量调节（0.2 = 20% 音量，可根据需要调整：0.1-1.0）
    const float VOLUME = 0.2f;
    
    const int FADE_SAMPLES = 200; // ~12ms @16kHz
    int sample_count = 0;
    
    while (file.available()) {
      int bytes_read = file.read((uint8_t*)mono_buffer, sizeof(mono_buffer));
      int samples_read = bytes_read / 2;
      
      if (samples_read <= 0) break;
      
      for (int i = 0; i < samples_read; i++) {
        int32_t s = (int32_t)(mono_buffer[i] * VOLUME);
        
        // 淡入：从 0 平滑增长
        if (sample_count < FADE_SAMPLES) {
          s = (s * sample_count) / FADE_SAMPLES;
        }
        
        // 限幅
        if (s > 30000) s = 30000;
        if (s < -30000) s = -30000;
        
        stereo_buffer[i * 2] = (int16_t)s;
        stereo_buffer[i * 2 + 1] = (int16_t)s;
        sample_count++;
      }
      
      i2s_write(I2S_NUM_0, stereo_buffer, samples_read * 2 * sizeof(int16_t), &bw, portMAX_DELAY);
    }
  } else {
    const int CHUNK_SIZE = 1024;
    uint8_t buffer[CHUNK_SIZE];
    
    while (file.available()) {
      size_t bytes_read = file.read(buffer, CHUNK_SIZE);
      size_t bytes_written = 0;
      i2s_write(I2S_NUM_0, buffer, bytes_read, &bytes_written, portMAX_DELAY);
    }
  }
  
  // 淡出：防止尾部冲击声
  int16_t fade_out[128] = {0};
  for (int i = 0; i < 8; i++) {
    i2s_write(I2S_NUM_0, fade_out, sizeof(fade_out), &bw, portMAX_DELAY);
  }
  i2s_zero_dma_buffer(I2S_NUM_0);
  
  file.close();
  isPlaying = false;
}

void listFiles() {
  Serial.println("\n=== SPIFFS Files ===");
  fs::File root = SPIFFS.open("/");
  fs::File file = root.openNextFile();
  while (file) {
    Serial.print("File: "); Serial.print(file.name());
    Serial.print(" Size: "); Serial.println(file.size());
    file = root.openNextFile();
  }
  Serial.println("=====================\n");
}

void setup() {
  // 优先初始化屏幕，减少闪屏
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setSwapBytes(true);
  
  Serial.begin(115200);
  delay(100);
  Serial.println("\n=== Starting ESP32-C3 ===");
  Serial.println("TFT init done");
  
  Serial.println("Initializing u8g2...");
  u8g2.begin(tft);
  u8g2.setFont(u8g2_font_wqy16_t_gb2312);
  Serial.println("u8g2 init done");
  
  // 其他初始化
  Serial.println("Mounting SPIFFS...");
  if (!SPIFFS.begin(true)) {
    Serial.println("SPIFFS mount failed!");
    for (;;);
  }
  Serial.println("SPIFFS mounted");
  listFiles();
  
  // 加载单词列表
  if (!loadWordList()) {
    Serial.println("Failed to load word list!");
    for (;;);
  }
  
  // 显示初始单词
  showWord();
  
  Serial.println("Initializing I2S...");
  initI2S(16000);
  Serial.println("I2S initialized");
  
  Serial.println("Initializing button...");
  pinMode(KEY_PIN, INPUT_PULLUP);
  Serial.println("Button initialized");
  
  Serial.println("Setup complete!");
}

void loop() {
  if (isPlaying) return;
  
  static unsigned long lastPressTime = 0;
  const unsigned long debounceDelay = 50;
  
  if (digitalRead(KEY_PIN) == LOW) {
    unsigned long now = millis();
    if (now - lastPressTime > debounceDelay) {
      lastPressTime = now;
      Serial.println("Button pressed!");
      
      i2s_zero_dma_buffer(I2S_NUM_0);
      delay(50);
      
      if (!showMean) {
        showMean = true;
        showWord();
        playWAV(wordList[idx].c_str());
      } else {
        showMean = false;
        idx = (idx + 1) % count;
        showWord();
        playWAV(wordList[idx].c_str());
      }
      
      // 等待按键释放，带超时保护
      unsigned long releaseTimeout = millis();
      while (digitalRead(KEY_PIN) == LOW) {
        if (millis() - releaseTimeout > 2000) {
          Serial.println("Button release timeout");
          break;
        }
        delay(10);
      }
      delay(50);
    }
  }
}
