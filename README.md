 * CHƯƠNG TRÌNH ĐỒNG HỒ POMODORO CHO ESP32

 * Chức năng:
 * 1. Hiển thị 00:00 khi khởi động.
 * 2. Nhấn nút BOOT (GPIO 0) để cài đặt thời gian: 5, 10, 15... 90 phút.
 *      - Mỗi lần nhấn sẽ tăng 5 phút và bắt đầu đếm ngược lại từ đầu.
 *      - Nếu đang ở 90 phút, nhấn tiếp sẽ về 00:00 (trạng thái IDLE).
 * 3. Khi đếm về 00:00, còi thụ động sẽ kêu "tít tít" trong 20 giây.
 * 4. Nhấn nút BOOT trong khi còi đang kêu sẽ tắt còi và đưa về trạng thái IDLE.
 * 5. Nhấn nút BOOT lần nữa (sau khi đã tắt còi) mới bắt đầu chu kỳ 5 phút mới.
 *
 * PHẦN CỨNG:
 * 1. ESP32 Dev Kit.
 * 2. Màn hình OLED SSD1306 128x64 I2C:
 * - SDA: Nối với chân GPIO 21 của ESP32
 * - SCL: Nối với chân GPIO 22 của ESP32
 * - VCC: Nối với 3.3V
 * - GND: Nối với GND
 * 3. Còi thụ động (Passive Buzzer):
 * - Cực (+): Nối với chân GPIO 2 của ESP32 (có thể thay đổi)
 * - Cực (-): Nối với GND
 * 4. Nút bấm: Sử dụng nút "BOOT" (GPIO 0) có sẵn trên bo mạch.
 *
 * THƯ VIỆN CẦN THIẾT (Cài đặt qua Arduino IDE Library Manager):
 * 1. Adafruit GFX Library
 * 2. Adafruit SSD1306
