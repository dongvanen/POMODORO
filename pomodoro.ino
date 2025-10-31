// --- 1. BAO GỒM CÁC THƯ VIỆN ---
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// --- 2. ĐỊNH NGHĨA CÁC CHÂN (PIN) VÀ THAM SỐ ---

// Màn hình
#define SCREEN_WIDTH 128 // Chiều rộng OLED
#define SCREEN_HEIGHT 64 // Chiều cao OLED
#define OLED_RESET -1    // Chân reset (không dùng)
#define SCREEN_ADDRESS 0x3C // Địa chỉ I2C của màn hình (có thể là 0x3D)

// Còi (Buzzer) - Sử dụng LEDC PWM của ESP32
#define BUZZER_PIN 2     // Chân nối với còi
#define BUZZER_CHANNEL 0  // Kênh LEDC (0-15)
#define BUZZER_FREQ 2000  // Tần số tiếng kêu (Hz)
#define BUZZER_RESOLUTION 8 // Độ phân giải (8-bit, 0-255)

// Nút bấm (Sử dụng nút BOOT)
#define BOOT_BUTTON_PIN 0 // Nút BOOT là GPIO 0

// --- 3. KHAI BÁO CÁC BIẾN TOÀN CỤC ---

// Đối tượng màn hình
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Trạng thái của máy (State Machine)
enum State {
  IDLE,     // Trạng thái nghỉ, hiển thị 00:00
  COUNTING, // Trạng thái đang đếm ngược
  ALARM     // Trạng thái đang báo động (kêu còi)
};
State currentState = IDLE;

// Biến xử lý nút bấm (chống dội - debounce)
bool lastButtonState = HIGH;      // Trạng thái nút lần đọc trước (GPIO 0 có pull-up)
unsigned long lastDebounceTime = 0; // Thời gian nhấn nút lần cuối
unsigned long debounceDelay = 50;   // Thời gian chờ chống dội (ms)

// Biến quản lý thời gian
int targetMinutes = 0;                  // Số phút mục tiêu (0, 5, 10, ...)
unsigned long countdownEndTime = 0;     // Mốc thời gian (millis) khi đếm ngược kết thúc

// Biến quản lý báo động
unsigned long alarmStartTime = 0;     // Mốc thời gian (millis) khi báo động bắt đầu
bool isBuzzerOn = false;              // Còi đang bật hay tắt (cho hiệu ứng tít tít)
unsigned long lastBeepTime = 0;       // Thời điểm "tít" cuối cùng
int beepDuration = 200;               // Thời gian mỗi "tít" (ms)
int alarmTotalDuration = 20000;       // Tổng thời gian báo động (20 giây)

// Biến kiểm soát việc vẽ lại màn hình (tránh nhấp nháy)
int lastDisplayedMinutes = -1;
int lastDisplayedSeconds = -1;


// --- 4. HÀM KHỞI TẠO (SETUP) ---
void setup() {
  Serial.begin(115200); // Mở cổng Serial để debug
  Serial.println("Khoi dong Dong ho Pomodoro...");

  // Khởi tạo chân nút bấm
  // Chân GPIO 0 (BOOT) đã có điện trở kéo lên (pull-up) bên ngoài
  pinMode(BOOT_BUTTON_PIN, INPUT);

  // Khởi tạo còi (Buzzer) - SỬA LỖI CHO API v3.x
  // 1. Xóa hàm 'ledcConfigure' (không còn tồn tại).
  // 2. Dùng hàm 'ledcAttach' mới với 3 tham số (pin, freq, resolution)
  //    Hàm này thay thế cả ledcConfigure và ledcAttach cũ.
  ledcAttach(BUZZER_PIN, BUZZER_FREQ, BUZZER_RESOLUTION);
  stopBuzzer(); // Đảm bảo còi tắt khi khởi động

  // Khởi tạo màn hình OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS)) {
    Serial.println(F("Khong tim thay man hinh SSD1306"));
    while (true); // Treo chương trình nếu không tìm thấy
  }

  // Xóa màn hình và hiển thị trạng thái ban đầu
  display.clearDisplay();
  display.setTextSize(4); // Kích thước chữ lớn
  display.setTextColor(SSD1306_WHITE);
  updateDisplay(0, 0); // Hiển thị "00:00"
}


// --- 5. VÒNG LẶP CHÍNH (LOOP) ---
void loop() {
  // Luôn kiểm tra nút bấm
  checkButton();

  // Xử lý logic dựa trên trạng thái hiện tại
  switch (currentState) {
    case IDLE:
      // Không làm gì, chỉ chờ nhấn nút
      break;
    case COUNTING:
      handleCountdown();
      break;
    case ALARM:
      handleAlarm();
      break;
  }
}


// --- 6. CÁC HÀM XỬ LÝ ---

/**
 * @brief Kiểm tra và xử lý việc nhấn nút (có chống dội)
 */
void checkButton() {
  bool currentButtonState = digitalRead(BOOT_BUTTON_PIN);

  // Phát hiện sườn xuống (nhấn nút)
  // (Nút BOOT được kéo lên HIGH, nhấn sẽ là LOW)
  if (currentButtonState == LOW && lastButtonState == HIGH) {
    if ((millis() - lastDebounceTime) > debounceDelay) {
      // Đã nhấn nút thành công
      handleButtonPress();
    }
    lastDebounceTime = millis();
  }
  
  lastButtonState = currentButtonState;
}

/**
 * @brief Xử lý logic khi nút được nhấn
 */
void handleButtonPress() {
  Serial.println("Da nhan nut!");

  switch (currentState) {
    case IDLE:
      // Khi đang ở IDLE, nhấn nút sẽ CÀI ĐẶT MỨC THỜI GIAN
      // (5, 10, 15, ..., 90, 0) và bắt đầu đếm
      targetMinutes += 5;
      if (targetMinutes > 90) {
        targetMinutes = 0; // Quay về 0
      }

      if (targetMinutes == 0) {
        // Nếu quay về 0 (IDLE), không làm gì cả, màn hình vẫn 00:00
        currentState = IDLE;
        countdownEndTime = 0;
        updateDisplay(0, 0);
        Serial.println("Chuyen sang IDLE");
      } else {
        // Nếu là 5, 10, ..., 90, bắt đầu đếm ngược
        currentState = COUNTING;
        // Tính mốc thời gian kết thúc
        countdownEndTime = millis() + (unsigned long)targetMinutes * 60 * 1000;
        Serial.print("Bat dau dem nguoc: ");
        Serial.print(targetMinutes);
        Serial.println(" phut");
        // Việc cập nhật hiển thị sẽ được handleCountdown() xử lý
      }
      break;

    case COUNTING: { // THÊM DẤU { TẠI ĐÂY
      // YÊU CẦU : Khi đang đếm, nhấn nút sẽ CỘNG THÊM 5 phút vào thời gian còn lại
      
      // 1. Lấy thời gian còn lại
      unsigned long remainingMillis = countdownEndTime - millis();
      
      // 2. Cộng thêm 5 phút
      remainingMillis += (5UL * 60 * 1000); // 5 phút (UL = Unsigned Long)

      // 3. Giới hạn tổng thời gian còn lại tối đa là 90 phút
      const unsigned long maxMillis = 90UL * 60 * 1000;
      if (remainingMillis > maxMillis) {
        remainingMillis = maxMillis;
        Serial.println("Da cong them 5 phut (dat gioi han 90 phut).");
      } else {
        Serial.println("Da cong them 5 phut.");
      }

      // 4. Đặt lại mốc thời gian kết thúc mới
      countdownEndTime = millis() + remainingMillis;
      
      // Chúng ta không thay đổi `targetMinutes` ở đây. 
      // `targetMinutes` sẽ được sử dụng lại khi vòng lặp quay về IDLE.
      break;
    } // VÀ THÊM DẤU } TẠI ĐÂY

    case ALARM:
      // Nếu đang báo động, nhấn nút CHỈ TẮT CÒI
      currentState = IDLE;
      targetMinutes = 0; // Reset số phút
      stopBuzzer();
      updateDisplay(0, 0); // Hiển thị lại 00:00
      Serial.println("Da tat bao dong. Tro ve IDLE.");
      break;
  }
}

/**
 * @brief Xử lý logic đếm ngược
 */
void handleCountdown() {
  unsigned long now = millis();

  // Kiểm tra xem đã hết giờ chưa
  if (now >= countdownEndTime) {
    // Hết giờ! Chuyển sang báo động
    currentState = ALARM;
    alarmStartTime = now;
    lastBeepTime = now;
    isBuzzerOn = true; // Bắt đầu bằng việc kêu
    updateDisplay(0, 0); // Hiển thị 00:00
    Serial.println("Het gio! Bat dau bao dong.");
  } else {
    // Vẫn đang đếm, cập nhật màn hình
    unsigned long remainingMillis = countdownEndTime - now;
    int remainingSeconds = (remainingMillis / 1000) % 60;
    int remainingMinutes = (remainingMillis / 1000) / 60;

    // Chỉ cập nhật màn hình nếu thời gian thay đổi (mỗi giây một lần)
    if (remainingMinutes != lastDisplayedMinutes || remainingSeconds != lastDisplayedSeconds) {
      updateDisplay(remainingMinutes, remainingSeconds);
    }
  }
}

/**
 * @brief Xử lý logic báo động (kêu còi "tít tít")
 */
void handleAlarm() {
  unsigned long now = millis();

  // 1. Kiểm tra xem đã hết 20 giây báo động chưa
  if (now - alarmStartTime >= alarmTotalDuration) {
    // Hết 20 giây, tự động tắt và về IDLE
    currentState = IDLE;
    targetMinutes = 0;
    stopBuzzer();
    updateDisplay(0, 0);
    Serial.println("Bao dong tu dong tat sau 20s.");
    return;
  }

  // 2. Nếu chưa hết 20 giây, xử lý "tít tít"
  if (now - lastBeepTime > beepDuration) {
    isBuzzerOn = !isBuzzerOn; // Đảo trạng thái còi
    if (isBuzzerOn) {
      startBuzzer();
    } else {
      stopBuzzer();
    }
    lastBeepTime = now; // Đặt lại mốc thời gian "tít"
  }
}

/**
 * @brief Cập nhật màn hình OLED với thời gian mm:ss
 * @param minutes Số phút
 * @param seconds Số giây
 */
void updateDisplay(int minutes, int seconds) {
  // Lưu lại giá trị cuối cùng để tránh vẽ lại không cần thiết
  lastDisplayedMinutes = minutes;
  lastDisplayedSeconds = seconds;

  display.clearDisplay();
  display.setCursor(4, 16); // Căn chỉnh vị trí (X, Y)
  
  char timeString[6]; // Chuỗi định dạng "mm:ss" (5 ký tự + null)
  sprintf(timeString, "%02d:%02d", minutes, seconds);
  
  display.print(timeString);
  display.display();
}

/**
 * @brief Bật còi
 */
void startBuzzer() {
  
  ledcWrite(BUZZER_PIN, 128); // 50% duty cycle (để kêu)
}

/**
 * @brief Tắt còi
 */
void stopBuzzer() {
  
  ledcWrite(BUZZER_PIN, 0); // 0% duty cycle (im lặng)
}



