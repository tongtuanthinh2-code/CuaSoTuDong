#include <Arduino.h>
#include <Adafruit_Fingerprint.h>
#include <DHT.h>
#include <Keypad.h>
#include <SoftwareSerial.h>

// --- PINOUT ---
#define RAIN_PIN A0
#define DHTPIN 4
#define DHTTYPE DHT11
#define OUT_M A1    
#define OUT_V A2    
#define OUT_T A3    // Đèn báo nhiệt độ
#define OUT_R 13    // Đèn báo mưa

// CHÂN LOGIC VÀ MOTOR
#define DOOR_LOGIC_PIN 0   // Chân xuất lệnh (1 = Mở, 0 = Đóng)
const int pinY = 9;        // Chân nhận tín hiệu Y để chạy Motor
const int pinMo = A4;      // Lệnh Mở Motor
const int pinDong = A5;    // Lệnh Đóng Motor

// Keypad (Đã sửa lại thành 4 Hàng x 3 Cột vì rút chân 9)
const byte ROWS = 4; const byte COLS = 3; 
char keys[ROWS][COLS] = {
  {'1','2','3'},
  {'4','5','6'},
  {'7','8','9'},
  {'*','0','#'}
};
byte rowPins[ROWS] = {8, 7, 6, 5}; 
byte colPins[COLS] = {12, 11, 10}; 
Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

SoftwareSerial mySerial(2, 3);
Adafruit_Fingerprint finger = Adafruit_Fingerprint(&mySerial);
DHT dht(DHTPIN, DHTTYPE);

const char password[] = "1237";
char input_code[5]; 
int char_count = 0;
unsigned long lastSensorRead = 0;

// Biến lưu trạng thái cũ của cửa để tránh in liên tục ra màn hình
int trangThaiCuaCu = -1; 

void enrollFinger(); 
uint8_t getFingerprintEnroll(int id);

void setup() {
  Serial.begin(9600);
  Serial.println("\n--- BO DIEU KHIEN MOTOR TUC THI (A4, A5) ---");

  // Cấu hình chân Motor và Tín hiệu
  pinMode(DOOR_LOGIC_PIN, OUTPUT);
  pinMode(pinMo, OUTPUT);
  pinMode(pinDong, OUTPUT);
  pinMode(pinY, INPUT); // Nhận tín hiệu Y

  // Cấu hình đèn báo
  pinMode(OUT_M, OUTPUT); pinMode(OUT_V, OUTPUT);
  pinMode(OUT_T, OUTPUT); pinMode(OUT_R, OUTPUT);

  // Mặc định lúc khởi động: Đóng cửa, Motor dừng
  digitalWrite(DOOR_LOGIC_PIN, LOW);
  digitalWrite(pinMo, LOW);
  digitalWrite(pinDong, LOW);

  dht.begin();
  finger.begin(57600); 

  if (finger.verifyPassword()) {
    Serial.println("OK: Da tim thay cam bien van tay!");
  } else {
    Serial.println("LOI: Khong tim thay van tay. Kiem tra day 2 & 3!");
  }
}

void loop() {
  // ========================================================
  // 1. XỬ LÝ MOTOR NGAY LẬP TỨC (Tuyệt đối không để độ trễ)
  // ========================================================
  int trangThaiY = digitalRead(pinY);

  // CHỈ THỰC HIỆN KHI TRẠNG THÁI Y THAY ĐỔI (Tránh spam lệnh và spam màn hình)
  if (trangThaiY != trangThaiCuaCu) { 
    if (trangThaiY == HIGH) { 
      // --- KỊCH BẢN MỞ CỬA (Y = 1) ---
      digitalWrite(pinDong, HIGH); // Tắt kênh Đóng trước để an toàn
      delay(100);                  // Dead-time an toàn cho L298N
      digitalWrite(pinMo, LOW);  // Bật kênh Mở
      
      Serial.println("\n=> [MOTOR L298N]: DANG QUAY MO CUA (A4 = 0, A5 = 1)");
    } 
    else { 
      // --- KỊCH BẢN ĐÓNG CỬA (Y = 0) ---
      digitalWrite(pinMo, HIGH);   // Tắt kênh Mở trước
      delay(100);                  
      digitalWrite(pinDong, LOW);// Bật kênh Đóng
      
      // ĐÂY LÀ DÒNG BẠN YÊU CẦU: IN RA KHI VÀO TRƯỜNG HỢP ĐÓNG CỬA
      Serial.println("\n=> [MOTOR L298N]: DANG QUAY DONG CUA (A4 = 1, A5 = 0)");
    }
    
    // Lưu lại trạng thái để vòng lặp sau không in nữa
    trangThaiCuaCu = trangThaiY; 
  }

  // ========================================================
  // 2. CẢM BIẾN CẢNH BÁO (Cập nhật mỗi 2 giây)
  // ========================================================
  if (millis() - lastSensorRead > 2000) {
    float t = dht.readTemperature();
    int rainVal = analogRead(RAIN_PIN);

    bool quaNong = (!isnan(t) && t >= 50.0);
    bool coMua = (rainVal < 500);

    int logicNhiet = quaNong ? 1 : 0;
    int logicMua = coMua ? 0 : 1;

    digitalWrite(OUT_T, logicNhiet);
    digitalWrite(OUT_R, logicMua); 

    // CHỈ IN THÔNG SỐ NẾU CÓ SỰ CỐ HOẶC BẠN MUỐN THEO DÕI
    // (Mình đã làm gọn lại để màn hình không bị rối khi check Motor)
    if (quaNong || coMua) {
      Serial.print("! WARNING: Nhiet do = "); Serial.print(t); 
      Serial.print("*C | Mua = "); Serial.println(rainVal);
    }
    lastSensorRead = millis();
  } 

  // ========================================================
  // 3. XỬ LÝ BÀN PHÍM (Đã dùng pass 8888 để lưu vân tay vì bỏ phím A)
  // ========================================================
  char key = keypad.getKey();
  if (key) {
    if (key == '*') { 
      char_count = 0;
      input_code[0] = '\0';
      Serial.println("\n[Da Xoa] Moi ban nhap lai mat khau tu dau...");
    } 
    else if (key == '#') { 
      input_code[char_count] = '\0';  
      Serial.println(); 
      
      if (strcmp(input_code, password) == 0) {
        Serial.println("PASS DUNG! Xuat muc 1 (MO CUA) trong 5 giay...");
        digitalWrite(OUT_M, HIGH);          
        digitalWrite(DOOR_LOGIC_PIN, HIGH); 



        delay(5000);                        
        digitalWrite(DOOR_LOGIC_PIN, LOW);  
        digitalWrite(OUT_M, LOW);           
        Serial.println("Da tra ve muc 0 (DONG CUA).");
      } 
      // NẾU NHẬP 8888 SẼ CHUYỂN SANG LƯU VÂN TAY MỚI
      else if (strcmp(input_code, "8888") == 0) {
        Serial.println("\nCHE DO: Luu van tay moi. Nhap 2 so ID...");
        enrollFinger();
      }
      else {
        Serial.println("PASS SAI! Vui long thu lai.");
      }
      
      char_count = 0;
      input_code[0] = '\0';
    } 
    else { 
      if (char_count < 4) { 
        input_code[char_count++] = key;
        Serial.print("* "); 
      } else {
        Serial.println("\nDa nhap du 4 so! Bam '#' de xac nhan hoac '*' de xoa.");
      }
    }
  }

  // ========================================================
  // 4. QUÉT VÂN TAY 
  // ========================================================
  if (finger.getImage() == FINGERPRINT_OK) {
    if (finger.image2Tz() == FINGERPRINT_OK && finger.fingerSearch() == FINGERPRINT_OK) {
      Serial.println("\nVAN TAY CHUAN! Xuat muc 1 (MO CUA) trong 5 giay...");
      digitalWrite(OUT_V, HIGH);          
      digitalWrite(DOOR_LOGIC_PIN, HIGH); 
      delay(5000);                        
      digitalWrite(DOOR_LOGIC_PIN, LOW);  
      digitalWrite(OUT_V, LOW);           
      Serial.println("Da tra ve muc 0 (DONG CUA).");
    } else {
      
    }
  }
}

// --- HÀM LƯU VÂN TAY ---
void enrollFinger() {
  int id = 0;
  char k1 = NO_KEY, k2 = NO_KEY;
  
  while ((k1 = keypad.getKey()) == NO_KEY);
  Serial.print("ID so thu nhat: "); Serial.println(k1);
  
  while ((k2 = keypad.getKey()) == NO_KEY);
  Serial.print("ID so thu hai: "); Serial.println(k2);
  
  id = (k1 - '0') * 10 + (k2 - '0');
  Serial.print("Bat dau luu ID: "); Serial.println(id);

  while (!getFingerprintEnroll(id));
  
  Serial.println("THANH CONG: Da luu van tay!");
  for(int i=0; i<3; i++) {
    digitalWrite(OUT_V, HIGH); delay(200);
    digitalWrite(OUT_V, LOW); delay(200);
  }
}

uint8_t getFingerprintEnroll(int id) {
  int p = -1;
  Serial.println("=> Dat ngon tay vao cam bien...");
  while (p != FINGERPRINT_OK) p = finger.getImage();
  p = finger.image2Tz(1);
  if (p != FINGERPRINT_OK) return 0;
  
  Serial.println("=> Bo tay ra...");
  delay(2000); 
  p = -1;
  
  Serial.println("=> Dat lai ngon tay lan nua...");
  while (p != FINGERPRINT_OK) p = finger.getImage();
  p = finger.image2Tz(2);
  if (p != FINGERPRINT_OK) return 0;

  p = finger.createModel();
  if (p == FINGERPRINT_OK) {
    p = finger.storeModel(id);
    if (p == FINGERPRINT_OK) return 1;
  }
  return 0;
}