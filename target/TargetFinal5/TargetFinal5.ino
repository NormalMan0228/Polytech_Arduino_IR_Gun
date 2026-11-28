// TargetFinal5.ino : 표적 보드
// 카드 → 60초 게임 → 맞은 표적 +1점, 서보로 쓰러뜨리고 1.5초 뒤 세움 → 결과 → 카드 대기
// 배선도: docs/target_wiring.svg
// 총 신호: IRremote 2.x irsend.sendNEC(0x20DF10EF, 32) 한 번 = 수신기 출력에 LOW 펄스 34개

#include <SPI.h>
#include <MFRC522.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>
#include <MsTimer2.h>        // 수업의 내부 타이머 인터럽트: 0.01초마다 남은 시간을 줄임

MFRC522 rfid(10, 9);                 // SS, RST (SPI는 D11~D13 고정)
LiquidCrystal_I2C lcd(0x27, 16, 2);  // 글자가 안 나오면 0x3F
Servo targets[2];

const int SERVO_PIN[2] = {8, 7};     // targets[0] = D8 서보, targets[1] = D7 서보
const int UP[2] = {90, 90};          // 서 있는 각도
const int DOWN[2] = {170, 10};       // 쓰러진 각도
const int BUZZER = 4;
const byte startUid[] = {0x13, 0x1E, 0x9E, 0x0F};  // [변경] 주상 카드 UID

const int GAME_CENTI = 6000;         // 60.00초
const unsigned long DOWN_MS = 1500;  // [변경] 쓰러진 뒤 세우기까지 1.5초 (원래 3초)
const int MIN_PULSES = 30;           // NEC 한 발 = 34개. 이보다 적으면 총 신호가 아님

volatile int pulses[2] = {0, 0};     // 수신기별 LOW 펄스 수 (ISR이 셈)
volatile unsigned long lastPulse = 0;
volatile int centi = 0;              // 남은 시간(0.01초 단위)
volatile bool tick = false;          // 타이머 ISR이 세우는 깃발

bool playing = false;
int score = 0;
int best = 0;                        // 전원이 꺼지면 0
bool isDown[2] = {false, false};
unsigned long downAt[2] = {0, 0};

// [변경] 수신기를 D5/D6 그대로 쓰기. D5/D6은 attachInterrupt가 안 되는 핀이라
// 핀 변화 인터럽트(PCINT2)로 받는다. HIGH->LOW로 떨어질 때만 센다.
byte lastPins = 0xFF;
ISR(PCINT2_vect) {
  byte pins = PIND;
  byte fell = lastPins & ~pins;      // 방금 LOW로 떨어진 핀
  lastPins = pins;
  if (fell & _BV(5)) { pulses[0]++; lastPulse = millis(); }  // 수신기 A(D5): D7 서보 표적에 붙음
  if (fell & _BV(6)) { pulses[1]++; lastPulse = millis(); }  // 수신기 B(D6): D8 서보 표적에 붙음
}
void onTick() {
  if (centi > 0) centi--;
  tick = true;
}

void beep(int ms) {
  digitalWrite(BUZZER, HIGH);
  delay(ms);
  digitalWrite(BUZZER, LOW);
}

void showIdle() {
  lcd.clear();
  lcd.print("Tap your card");
  lcd.setCursor(0, 1);
  lcd.print("BEST ");
  lcd.print(best);
}

void showTime(int c) {               // 6000 → "60.00"
  lcd.setCursor(6, 0);
  if (c < 1000) lcd.print(' ');
  lcd.print(c / 100);
  lcd.print('.');
  if (c % 100 < 10) lcd.print('0');
  lcd.print(c % 100);
}

void showScore() {
  lcd.setCursor(6, 1);
  lcd.print(score);
}

void raiseAll() {
  for (int i = 0; i < 2; i++) {
    targets[i].write(UP[i]);
    isDown[i] = false;
  }
}

void clearPulses() {
  noInterrupts();
  pulses[0] = pulses[1] = 0;
  interrupts();
}

void startGame() {
  score = 0;
  centi = GAME_CENTI;                // 타이머가 멈춰 있을 때라 바로 써도 됨
  clearPulses();
  raiseAll();
  lcd.clear();
  lcd.print("TIME");
  lcd.setCursor(0, 1);
  lcd.print("SCORE");
  showTime(GAME_CENTI);
  showScore();
  playing = true;
  MsTimer2::start();
  beep(150);
  Serial.write('@');                 // [추가] 총에 시작 알림 -> 10발
}

void endGame() {
  MsTimer2::stop();
  Serial.write('$');                 // [추가] 총에 끝 알림 -> 사격 잠금
  playing = false;
  raiseAll();
  lcd.clear();
  lcd.print(score > best ? "NEW BEST!" : "TIME UP");
  lcd.setCursor(0, 1);
  lcd.print("SCORE ");
  lcd.print(score);
  if (score > best) best = score;
  beep(800);
  delay(2000);                       // 결과 약 3초 (게임이 끝난 뒤라 멈춰도 됨)
  showIdle();
}

void hit(int i) {
  if (isDown[i]) return;             // 이미 쓰러진 표적은 점수 없음
  score++;
  showScore();
  targets[i].write(DOWN[i]);
  isDown[i] = true;
  downAt[i] = millis();
  Serial.write('!');                 // [추가] 총에 명중 알림 -> 진동
  beep(80); delay(40); beep(30);     // [변경] 탕 소리 (원래 beep(60))
}

int checkShot() {                    // 신호가 끝났으면 어느 표적인지 돌려줌, 아니면 -1
  noInterrupts();
  int a = pulses[0];
  int b = pulses[1];
  unsigned long last = lastPulse;
  interrupts();
  if (a + b == 0 || millis() - last < 100) return -1;  // 신호 없음 또는 아직 받는 중

  clearPulses();
  Serial.print("RX ");
  Serial.print(a);
  Serial.print(" / ");
  Serial.println(b);
  if (a < MIN_PULSES && b < MIN_PULSES) return -1;    // 잡음이나 다른 리모컨
  if (a == b) return -1;                              // 둘 다 같으면 판정 안 함
  return a > b ? 1 : 0;              // [변경] D5가 많으면 targets[1](D7 서보), D6이 많으면 targets[0](D8 서보) (반대로 내려가던 것 수정)
}

bool cardOk() {                      // 수업 RfidStart와 같은 uidByte 비교
  if (!rfid.PICC_IsNewCardPresent() || !rfid.PICC_ReadCardSerial()) return false;
  bool ok = rfid.uid.size == sizeof(startUid);
  Serial.print("UID:");
  for (byte i = 0; i < rfid.uid.size; i++) {
    byte value = rfid.uid.uidByte[i];
    Serial.print(' ');
    if (value < 0x10) Serial.print('0');
    Serial.print(value, HEX);
    if (ok && value != startUid[i]) ok = false;
  }
  Serial.println(ok ? "  START" : "  DENIED");
  rfid.PICC_HaltA();
  return ok;
}

void setup() {
  Serial.begin(9600);
  pinMode(BUZZER, OUTPUT);
  for (int i = 0; i < 2; i++) targets[i].attach(SERVO_PIN[i]);
  raiseAll();
  SPI.begin();
  rfid.PCD_Init();
  lcd.init();
  lcd.backlight();
  pinMode(5, INPUT);                 // [변경] 수신기 A D5 (D7 서보 표적)
  pinMode(6, INPUT);                 // [변경] 수신기 B D6 (D8 서보 표적)
  PCICR |= _BV(PCIE2);               // [변경] D0~D7 핀 변화 인터럽트 켜기
  PCMSK2 |= _BV(PCINT21) | _BV(PCINT22);  // 그중 D5, D6만 보기
  MsTimer2::set(10, onTick);         // 10ms마다 onTick (start는 게임 시작 때)
  showIdle();
  Serial.println("READY  s=시작  1/2=표적 맞힘 테스트");
}

void loop() {
  char key = Serial.read();          // USB 시리얼 테스트용 (총 없이 시험)

  if (!playing) {
    if (key == 's' || cardOk()) {
      lcd.clear();
      lcd.print("READY");          // [추가] 카드 대면 READY 3초 뒤 시작
      delay(3000);                 // 게임 전이라 멈춰도 됨
      startGame();
    }
    clearPulses();                   // 대기 중에 받은 신호는 버림
    return;
  }

  if (key == '1') hit(0);
  if (key == '2') hit(1);
  int t = checkShot();
  if (t >= 0) hit(t);
  if (key == 'n') { endGame(); return; }  // [추가] 총이 10발 다 씀 -> 게임 종료 (마지막 발 판정 뒤)

  for (int i = 0; i < 2; i++) {      // 쓰러진 지 DOWN_MS(1.5초) 지난 표적 세우기
    if (isDown[i] && millis() - downAt[i] >= DOWN_MS) {
      targets[i].write(UP[i]);
      isDown[i] = false;
    }
  }

  if (tick) {
    tick = false;
    noInterrupts();
    int c = centi;
    interrupts();
    showTime(c);
    if (c == 0) endGame();
  }
}
