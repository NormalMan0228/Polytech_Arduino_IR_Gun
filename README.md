# Polytech Arduino IR Gun

아두이노 우노 두 대로 만든 **적외선(IR) 사격 게임**입니다.

- **총**: 방아쇠를 당기면 IR 신호를 쏘고, RGB LED로 남은 탄약을 보여 주고, 명중하면 진동합니다.
- **표적**: RFID 카드로 60초 게임을 시작하고, IR 수신기로 명중을 판정해 서보로 표적을 쓰러뜨리고, LCD에 점수를 표시합니다.
- 두 보드는 **유선 시리얼(9600bps)** 로 신호를 주고받습니다.

## 폴더 구성

| 경로 | 내용 |
|---|---|
| [`gun/GunFinal5/GunFinal5.ino`](gun/GunFinal5/GunFinal5.ino) | 총 보드 코드 |
| [`target/TargetFinal5/TargetFinal5.ino`](target/TargetFinal5/TargetFinal5.ino) | 표적 보드 코드 |
| [`docs/gun_wiring.svg`](docs/gun_wiring.svg) | 총 배선도 (코드 기준으로 새로 그림) |
| [`docs/target_wiring.svg`](docs/target_wiring.svg) | 표적 배선도 (코드 기준으로 새로 그림) |
| [`docs/reference/`](docs/reference) | 예전 배선도 원본 (아래 "예전 그림과 다른 점" 참고) |

## 배선도

### 총
![총 배선도](docs/gun_wiring.svg)

### 표적
![표적 배선도](docs/target_wiring.svg)

## 핀 정리

### 총 (GunFinal5)
| 핀 | 연결 | 코드 |
|---|---|---|
| D2 | 방아쇠 스위치 → GND | `INPUT_PULLUP`, `FALLING` 인터럽트 |
| D3 | 1kΩ → Q1 베이스 (IR LED 구동) | IRremote 2.x 송신 핀 (Uno 고정) |
| D4 / D6 / D5 | 220Ω → RGB 모듈 R / G / B | 탄약 색 표시 |
| D9 | 470Ω → Q2 베이스 (진동 모터 구동) | `vibrate()` 300ms |
| D10 | ← 표적 D1 TX | `SoftwareSerial` RX |
| D11 | → 표적 D0 RX | `SoftwareSerial` TX |
| 5V | 220Ω → IR LED + | |
| 3.3V | 진동 모터 +, 1N4148 캐소드 | |
| GND | 공통 GND, 표적 GND와 연결 | |

### 표적 (TargetFinal5)
| 핀 | 연결 | 코드 |
|---|---|---|
| D10 / D13 / D11 / D12 / D9 | RC522 SDA(SS) / SCK / MOSI / MISO / RST | `MFRC522 rfid(10, 9)` |
| A4 / A5 | LCD I2C SDA / SCL | `LiquidCrystal_I2C lcd(0x27, 16, 2)` |
| D5 | IR 수신기 A (D7 서보 표적에 부착) | PCINT21, `pulses[0]` |
| D6 | IR 수신기 B (D8 서보 표적에 부착) | PCINT22, `pulses[1]` |
| D4 | 능동 부저 + | `BUZZER` |
| D8 | 서보 `targets[0]` | 세움 90°, 쓰러짐 170° |
| D7 | 서보 `targets[1]` | 세움 90°, 쓰러짐 10° |
| D1 TX | → 총 D10 | `Serial.write('@' / '!' / '$')` |
| D0 RX | ← 총 D11 | `'n'` 수신 |
| 5V | LCD, RC522, IR 수신기 2개 VCC | RC522도 5V에 연결 (아래 참고) |
| GND | 공통 GND, 총 GND, AA×4의 − | |

서보 2개는 **AA×4(6V)** 로 따로 전원을 받고, 6V와 GND 사이에 470–1000µF 전해 콘덴서를 답니다.

## 두 보드가 주고받는 글자

| 방향 | 글자 | 의미 | 받는 쪽 동작 |
|---|---|---|---|
| 표적 → 총 | `@` | 게임 시작 | 10발 장전 |
| 표적 → 총 | `!` | 명중 | 진동 300ms |
| 표적 → 총 | `$` | 게임 끝 | 탄약 0 → 사격 잠금 |
| 총 → 표적 | `n` | 10발 다 씀 | 마지막 발 판정 뒤 게임 종료 |

> 표적은 디버그 출력(`UID:`, `RX a / b`)도 같은 선으로 보내기 때문에 총이 그 글자도 받습니다.
> 지금은 `@ ! $` 가 들어 있지 않아서 문제없지만, 디버그 메시지를 추가할 때 이 세 글자는 피하세요.

## 게임 흐름

1. 표적 LCD에 `Tap your card` → 등록된 카드(UID `13 1E 9E 0F`)를 대면 `READY` 3초.
2. 게임 시작: 표적이 `@` 전송 → 총 RGB가 흰색(10발).
3. 방아쇠 → 총이 NEC 신호(`0x20DF10EF`) 한 발 발사, 탄약 1 감소 (간격 0.5초).
4. 표적은 두 수신기의 펄스 수를 세서 더 많이 받은 쪽을 명중으로 판정 → 서보로 쓰러뜨리고 1.5초 뒤 세움, `!` 전송 → 총 진동.
5. 60초가 지나거나 총이 10발을 다 쏘면(`n`) 게임 종료 → 점수와 최고 점수 표시.

## 다시 만들면서 배우는 순서

한 번에 다 조립하지 말고, 아래 순서로 **하나씩 만들고 시리얼 모니터로 확인**하는 걸 추천합니다.

**총**
1. **방아쇠 (D2)** — `INPUT_PULLUP`과 외부 인터럽트(`attachInterrupt`), 채터링을 거르는 20ms 재확인.
2. **RGB 탄약 표시 (D4/D6/D5)** — `showAmmo()`로 탄약 수에 따라 색 바꾸기.
3. **IR 송신 (D3 + Q1)** — 트랜지스터로 LED 구동, `irsend.sendNEC()`.
4. **진동 (D9 + Q2)** — 트랜지스터와 역전압 보호 다이오드.

**표적**

5. **LCD (A4/A5)** — I2C, 화면에 글자 쓰기. 안 나오면 주소 `0x3F` 시도.
6. **RFID (SPI)** — 카드 UID 읽고 비교하기 (`cardOk()`).
7. **IR 수신 (D5/D6)** — 핀 변화 인터럽트(PCINT2)로 펄스 수 세기, `checkShot()`.
8. **서보 + 부저** — 표적 쓰러뜨리고 세우기, 외부 전원(AA×4)과 공통 GND.
9. **타이머 (MsTimer2)** — 10ms마다 남은 시간 줄이기.

**연결**

10. **두 보드 시리얼 연결** — 총 `SoftwareSerial(10, 11)` ↔ 표적 `Serial`(D0/D1), TX와 RX는 엇갈려서.

> 표적은 시리얼 모니터에서 `s`(시작), `1`/`2`(표적 맞힘), `n`(종료)을 입력하면 총 없이도 시험할 수 있어요.

## 필요한 라이브러리

| 라이브러리 | 사용 보드 | 비고 |
|---|---|---|
| IRremote **2.x** | 총 | `irsend.sendNEC(data, 32)` 형식. 3.x 이상은 API가 달라요 |
| SoftwareSerial | 총 | 아두이노 기본 포함 |
| MFRC522 | 표적 | |
| LiquidCrystal_I2C | 표적 | |
| Servo | 표적 | 아두이노 기본 포함 |
| MsTimer2 | 표적 | |

## 업로드할 때 주의

- **표적 보드**는 D0/D1을 총과의 통신에 쓰는데, 이 핀은 USB 업로드와 같은 선입니다. **업로드 전에 표적 D0·D1에 꽂힌 두 선을 빼고**, 업로드가 끝나면 다시 꽂으세요.
- 총 보드는 D10/D11을 쓰므로 그대로 업로드해도 됩니다.

## 예전 그림과 다른 점

[`docs/reference/`](docs/reference) 에 있는 예전 배선도와 코드를 비교해서 확인한 내용입니다.

| 항목 | 예전 그림 | 실제 / 코드 |
|---|---|---|
| 총 쪽 통신선 | 총 D0 / D1 | **총 D10(RX) / D11(TX)** — 새 배선도에 반영 |
| 총 브레드보드 그림 | 표적 통신선 없음 (5·6행 "예비") | D10, D11, GND를 표적과 연결해야 함 |
| RC522 전원 | 3.3V 핀이 5V 레일에 연결 | 실제로도 5V로 사용 중 (3.3V에서는 불안정한 경우가 많음) |
| IR 수신기 ↔ 서보 짝 | 표시 없음 | 코드상 D5 수신기 = D7 서보 표적, D6 수신기 = D8 서보 표적 |

브레드보드의 실제 꽂는 위치(행·열)는 [`docs/reference/gun_breadboard_old.webp`](docs/reference/gun_breadboard_old.webp)가 자세하니 참고하되, 통신선 3개는 위 표대로 추가하세요.
