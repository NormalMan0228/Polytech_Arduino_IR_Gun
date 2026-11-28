// GunFinal5.ino : 총 보드. 방아쇠(D2 외부 인터럽트) -> IR 송신(D3), RGB 탄약(D4/D6/D5), 진동(D9), 표적과 유선 시리얼(D10/D11)
// 배선도: docs/gun_wiring.svg
#include <IRremote.h>   // 수신기가 알아듣는 38kHz NEC 신호를 만들기 위해 필요
#include <SoftwareSerial.h>        // D0/D1(USB)은 그대로 두고 다른 핀으로 표적과 통신
SoftwareSerial target(10, 11);     // RX=D10 <- 표적 TX(D1), TX=D11 -> 표적 RX(D0)

IRsend irsend;          // Uno 송신 핀은 D3 고정
const int BUTTON = 2, RED = 4, BLUE = 5, GREEN = 6, MOTOR = 9;

volatile bool pressed = false;  // 인터럽트가 세우는 깃발
int ammo = 0;   // [변경] 카드로 시작('@')하기 전에는 잠금
unsigned long lastShot = 0;

void onPress() { pressed = true; }

void showAmmo() {
  digitalWrite(RED, ammo == 10 || (ammo >= 1 && ammo <= 3));  // 흰색(10)·빨강(1~3)
  digitalWrite(GREEN, ammo >= 7);                              // 흰색(10)·초록(7~9)
  digitalWrite(BLUE, ammo == 10 || (ammo >= 4 && ammo <= 6));  // 흰색(10)·파랑(4~6), 0발은 모두 꺼짐
}

void vibrate() {
  digitalWrite(MOTOR, HIGH);
  delay(300);
  digitalWrite(MOTOR, LOW);
}

void setup() {
  Serial.begin(9600);
  target.begin(9600);
  pinMode(BUTTON, INPUT_PULLUP);
  pinMode(RED, OUTPUT);
  pinMode(GREEN, OUTPUT);
  pinMode(BLUE, OUTPUT);
  pinMode(MOTOR, OUTPUT);
  attachInterrupt(digitalPinToInterrupt(BUTTON), onPress, FALLING);
  showAmmo();
}

void loop() {
  if (pressed) {
    pressed = false;
    delay(20);  // 접점 튐이 끝난 뒤에도 눌려 있어야 진짜 누름
    if (digitalRead(BUTTON) == LOW && ammo > 0 && (ammo == 10 || millis() - lastShot >= 500)) {  // [변경] 사격 간격 0.5초 (원래 1초)
      irsend.sendNEC(0x20DF10EF, 32);
      ammo--;
      lastShot = millis();
      showAmmo();
      Serial.print("SHOT ");
      Serial.println(ammo);
      if (ammo == 0) {         // [추가] 마지막 발이면
        delay(300);            // 표적이 마지막 발 명중 판정할 시간
        target.write('n');     // 표적에 탄약 없음 -> 게임 종료
      }
    }
  }

  char c = target.read();                    // 표적이 보낸 글자 한 개
  if (c == '!') vibrate();                   // 명중: 진동
  if (c == '@') { ammo = 10; showAmmo(); }   // 게임 시작: 10발 재장전
  if (c == '$') { ammo = 0; showAmmo(); }    // 게임 끝: 사격 잠금
}
