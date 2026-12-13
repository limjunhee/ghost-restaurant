# 귀식당 (鬼食堂)

> 실제 날씨를 받아와 매 영업일의 날씨와 음식 가격이 달라지는, 조선시대 배경의 2.5D 타이쿤 게임
> 대학교 졸업작품 · 2026.01 ~ 2026.10 · 2026.10 코엑스 전시

<!-- 대표 스크린샷 1장 -->
![메인 화면](docs/images/main.png)

▶ **시연 영상:** [YouTube 링크](https://youtu.be/JKR_REql78w)

---

## 📌 이 저장소에 대해

개발 당시에는 팀 공유 드라이브로 프로젝트 파일을 주고받으며 작업했고, 이 저장소는 **프로젝트 종료 후 제가 작성한 C++ 코드와 설계 내용을 정리한 아카이브**입니다.

- 포함: 본인이 작성한 C++ 소스(`Source/`), 설계·트러블슈팅 문서, 스크린샷
- 미포함: 팀원이 제작한 맵·UI·사운드·영상 에셋, 팀원이 작성한 C++ 코드(호랑이 AI, 채집 오브젝트, 나무 베기 미니게임), 블루프린트 원본(`.uasset`)
- 블루프린트는 캡처 이미지와 [blueprintUE](https://blueprintue.com) 링크로 대신합니다.
- 에셋이 빠져 있어 이 저장소만으로는 빌드·실행되지 않습니다.

---

## 👥 팀 구성 — 몽작소

| 이름 | 역할 |
|---|---|
| 김수빈 | 기획 |
| 박원빈 | 인게임 맵 디자인 |
| 김예은 | UI 디자인 |
| **임준희 (본인)** | **게임 플레이 로직 개발 (C++ / Blueprint), 프로젝트 통합** |

**담당 작업**
- 외부 API 연동: OpenWeatherMap 실시간 기온, OpenAI 상인 대화
- 날씨 → 하늘 연출 · 환경음 · 가격 배율로 이어지는 날씨 시스템
- 인벤토리, 조리 판정, 판매 정산, 일일 매출 집계
- 엔딩 3분기, 맵 이동 시 유지되는 게임 데이터(GameInstance) 설계
- 캐릭터 외곽선 시스템, 팀원 에셋 통합, 전시용 패키징

---

## 🛠 기술 스택

| 구분 | 사용 기술 |
|---|---|
| 엔진 | Unreal Engine 5.4 (Paper2D) |
| 언어 | C++, Blueprint |
| 외부 API | OpenWeatherMap (Current Weather), OpenAI Chat Completions (`gpt-4o-mini`) |
| 주요 모듈 | HTTP, Json, UMG, EnhancedInput |
| 플러그인 | Ultra Dynamic Sky |
| 도구 | Visual Studio 2022 |

---

## 🎮 게임 흐름

7일 동안 숲 → 시장 → 주방을 돌며 귀신 손님에게 음식을 팔고, 모은 엔딩 엽전에 따라 엔딩이 갈립니다.

```
[게임 실행]
  └ ☁① 실제 기온 받아오기 : OpenWeatherMap(안양) → 기준 기온 저장 (통신 실패 시 20도)

[메인 메뉴 → 새 게임]
  └ ☁② 1일 차 기온 = 실제 기온

┌──────────── 하루 루프 (7일) ────────────┐
│ 숲   : 나무 채집·판매, 호랑이 회피     ☁④ 하늘·환경음
│ 시장 : 식재료 구매, AI 상인 대화       ☁④ 하늘·환경음  ☁⑤ 구매가에 날씨 배율
│ 주방 : 조리 → 귀신 손님 서빙           ☁④ 하늘          ☁⑤ 판매가에 날씨 배율
│ 정산 창 : 판매 수·수익 확인 → [다음 날]
│   └ ☁③ 다음 날 기온 = 실제 기온 + (−20 / 0 / +20 랜덤) → 날씨 상태·프리셋 결정
└─────────────────────────────────────────┘
[7일 차 종료] → 엔딩 엽전으로 3분기
```

> 1일 차는 ③을 거치지 않아 하늘은 기본 맑음이고, 날씨 아이콘과 가격만 실제 기온을 따릅니다.

| 날씨 상태 | 게임 속 기온 | 하늘 프리셋 (50% 확률) |
|---|---|---|
| 정상 | 11 ~ 29도 | 맑음 / 구름 조금 |
| 더움 | 30도 이상 | 황사 / 비 |
| 추움 | 10도 이하 | 잔뜩 흐림 / 눈 |

<!-- 날씨별 화면 2~3장 -->
| 맑은 날 | 눈 오는 날 | 더운 날 |
|---|---|---|
| ![](docs/images/weather_clear.png) | ![](docs/images/weather_snow.png) | ![](docs/images/weather_hot.png) |

---

## ⚙️ 주요 구현

> 아래 코드는 핵심 부분만 발췌·축약했습니다. 전체 코드는 [`Source/`](Source/GhostRestaurant)에 있습니다.

### 1. 날씨 파이프라인 — `APIManager`

`UGameInstanceSubsystem`으로 만들어 모든 맵이 같은 기온 값을 공유합니다. 기온에서 날씨 상태를 판정하는 기준을 C++ 한 곳에 두고, 하늘 연출·환경음·가격 배율이 모두 이 상태 하나를 따르도록 했습니다.

```cpp
// 응답 수신 — 성공이든 실패든 UI에 완료를 알린다
if (JsonObject->TryGetObjectField(TEXT("main"), MainObj))
{
    CurrentRealTemp = FMath::RoundToInt((*MainObj)->GetNumberField(TEXT("temp")));
    BaseRealTemp = CurrentRealTemp;            // 1일 차 기준 기온 보관
    bParsed = true;
}
if (!bParsed)                                  // 인터넷 없음 · 타임아웃 · 파싱 실패
{
    CurrentRealTemp = BaseRealTemp = DefaultTempWithoutKey;   // 20도
}
OnWeatherDataReadyDelegate.Broadcast();

// 2일 차부터는 기준 기온에 −20 / 0 / +20 중 하나를 더한다
void UAPIManager::CalculateDailyTemp(int32 InCurrentDay)
{
    if (InCurrentDay == 1) { CurrentRealTemp = BaseRealTemp; return; }
    TArray<int32> TempOffsets = { -20, 0, 20 };
    CurrentRealTemp = BaseRealTemp + TempOffsets[FMath::RandRange(0, TempOffsets.Num() - 1)];
}

EWeatherState UAPIManager::GetCurrentWeatherState() const
{
    if (CurrentRealTemp >= 30) return EWeatherState::Hot;
    if (CurrentRealTemp <= 10) return EWeatherState::Cold;
    return EWeatherState::Normal;
}
```

- 처음에는 판정 함수가 블루프린트 라이브러리에 있어 C++(판매 정산)에서 호출할 수 없었습니다. 기준을 C++에 한 번 더 쓰면 판정 기준이 두 곳이 되므로, **판정 자체를 C++로 옮기고 블루프린트 함수는 이름·입출력을 유지한 채 내부만 교체**했습니다. 그래서 이 함수를 쓰던 위젯 3개는 수정하지 않았습니다.
- 전시장 네트워크가 불안정할 수 있어, 통신에 실패해도 기본 기온 20도로 게임이 그대로 진행되도록 했습니다. OpenAI 대화도 실패 시 대체 대사를 출력합니다.

| API | 호출 시점 | 요청 | 사용하는 응답 | 실패 시 |
|---|---|---|---|---|
| OpenWeatherMap | 게임 실행 시 1회 | GET `Anyang,KR`, 타임아웃 10초 | `main.temp` | 기본 20도 |
| OpenAI Chat Completions | 상인에게 말을 걸 때 | POST `gpt-4o-mini`, system = 상인 페르소나 | `choices[0].message.content` | 대체 대사 |

**블루프린트**
- 다음 날 날씨 결정 (`WBP_TimeOverAlertKitchen`, 흐름도 ③) — 기온 → 날씨 상태 → 상태별 하늘 프리셋 2종 중 50% 선택: [blueprintUE](https://blueprintue.com/blueprint/omfg65-l/)
- 맵 진입 시 하늘 적용 (`Forest` 레벨 블루프린트, 흐름도 ④) — `TargetUDSWeather` 문자열로 분기해 Ultra Dynamic Weather 프리셋을 즉시 전환: [blueprintUE](https://blueprintue.com/blueprint/uv2x7s2y/)

### 2. 판매 정산 — `AMyPlayer::ExecuteSale`

음식 가격은 데이터 테이블의 기본가에 날씨 배율을 곱해 정합니다. 냉면·물회는 더운 날, 국밥·탕은 추운 날 비싸지는 식으로 음식마다 배율이 다릅니다.

```cpp
FItemPriceData* Row = PriceTable->FindRow<FItemPriceData>(ItemID, ContextString);

float WeatherMult = 1.0f;
switch (API->GetCurrentWeatherState())
{
case EWeatherState::Hot:  WeatherMult = Row->HotMultiplier;  break;
case EWeatherState::Cold: WeatherMult = Row->ColdMultiplier; break;
default: break;                                // 정상 날씨는 보정 없음
}
if (WeatherMult <= 0.f) WeatherMult = 1.0f;    // 배율을 비워 둔 행 방어

int32 TotalPrice = FMath::RoundToInt(Row->BasePrice * Amount * WeatherMult);

// 특급 요리일수록 팁 확률이 높다 (특급 30% / 일반 15%)
const bool bIsSpecial = ItemID.ToString().EndsWith(TEXT("_special"));
if (FMath::FRand() < (bIsSpecial ? 0.30f : 0.15f))
    TotalPrice += TipAmount * Amount;

// 엔딩 엽전과 일일 통계를 같은 값으로, 같은 시점에 갱신
AddEndingCoin(TotalPrice);
GI->Daily_Revenue   += TotalPrice;
GI->Daily_FoodsSold += Amount;
```

- 재고 차감에 성공했을 때만 정산하고, 실패하면 `false`를 돌려줘 블루프린트가 손님 처리를 결정하게 했습니다.
- 마지막 세 줄은 아래 트러블슈팅 ①의 결과입니다.

### 3. 맵 이동에도 유지되는 데이터 — `UGhostRestaurantGameInstance`

`OpenLevel`로 맵을 옮기면 레벨의 액터가 모두 파괴됩니다. 처음에는 엽전이 플레이어 액터에 있어서 **맵을 옮길 때마다 일반 엽전이 시작 금액 100으로 돌아가고, 엔딩 엽전은 항상 0**이었습니다. 돈이 모자라면 공짜로 채워지고 많으면 사라지니 가격 밸런스가 전혀 의미가 없었습니다.

유지해야 하는 값을 GameInstance 한 곳으로 옮기고, 복사본을 따로 두지 않았습니다.

```
UGhostRestaurantGameInstance
  CurrentDay, CurrentMoney(일반 엽전), EndingCoin(엔딩 엽전)
  SavedInventory[] { ItemID, Quantity }
  Daily_Revenue / Daily_FoodsSold / Daily_CollectedWood / Daily_StolenWood
  DiscoveredRecipes, KnownIngredients, SeenTutorialIDs
```

- `BuyItem` / `SellItem` / `AddEndingCoin`은 **함수 시그니처를 유지한 채 내부만 GameInstance를 보도록** 바꿔, 이 함수를 호출하던 위젯·블루프린트는 하나도 고치지 않았습니다.
- 흩어져 있던 초기화 노드 9개를 `ResetProgress()` 하나로 모았습니다. 옮기는 과정에서 기존 노드가 튜토리얼 기록도 지우고 있었다는 걸 발견해 함께 포함했습니다. 빠뜨렸다면 새 게임에서 튜토리얼이 뜨지 않았을 것입니다.

**데이터 구조**

| 구분 | 수명 | 내용 |
|---|---|---|
| 데이터 테이블 `DT_ItemPrices` / `DT_FoodPrices` | 고정, 읽기 전용 | 행 구조체 `FItemPriceData` — 이름, 기본가, 더움/추움 배율, 필요 재료(`재료ID → 개수`) |
| `UGhostRestaurantGameInstance` | 게임 실행 중 유지, 새 게임 시 초기화 | 위 목록 |
| `UAPIManager` | 게임 실행 중 유지 | 기준 기온, 현재 기온, 하늘 프리셋 |

### 4. 엔딩 3분기

7일 차가 끝나면 엔딩 엽전으로 엔딩이 갈립니다.

```cpp
EEndingType UGhostRestaurantGameInstance::GetEndingType() const
{
    if (EndingCoin >= EndingThreshold_Famous) return EEndingType::Famous;  // 500 이상: 이름난 귀식당
    if (EndingCoin >= EndingThreshold_Local)  return EEndingType::Local;   // 300 이상: 동네 귀식당
    return EEndingType::Closed;                                            // 그 외: 문 닫은 귀식당
}
```

- 높은 등급부터 `>=`로만 검사해, 경계값(300, 500)이 어느 분기에도 걸리지 않는 구멍이 생기지 않게 했습니다.
- 임계값을 상수로 빼 두어, 밸런스 조정으로 450/900 → 300/500으로 낮출 때 판정 로직과 블루프린트는 건드리지 않고 숫자 두 개만 바꿨습니다.

### 5. 캐릭터 외곽선 — Custom Stencil + 포스트 프로세스 (C++ 없이 구현)

비·눈 연출에서 캐릭터가 배경에 묻히는 문제를 해결하려고 픽셀 외곽선을 넣었습니다.

- 캐릭터 스프라이트에 Custom Depth / Stencil(ID 1)을 켜고, 포스트 프로세스 머티리얼 `M_PixelOutline`이 스텐실 경계를 따라 외곽선을 그립니다.
- 외곽선이 블룸에 번지는 문제 → 머티리얼 적용 위치를 톤매핑 이후로 변경
- 밤 맵에서 캐릭터만 하얗게 뜨는 문제 → 조명을 받지 않는 Unlit 스프라이트가 자동 노출에 증폭된 것이 원인. Lit 머티리얼로 바꾸고 노출 설정은 원래대로 되돌림
- NPC 블루프린트를 여러 곳에서 재사용하는 구조라 인스턴스 단위로 제어해 **상인 NPC에만** 외곽선을 적용 → "말을 걸 수 있는 대상" 표시 역할도 하게 됨

<!-- 외곽선 적용 전/후 캡처 -->

### 6. API 키 분리

처음에는 API 키가 `APIManager.cpp`에 문자열로 들어 있었습니다. 키를 `Config/ApiKeys.ini`로 옮겨 실행 시 읽도록 바꾸고, 키 파일이 없으면 통신을 생략하고 기본값으로 동작하게 했습니다. ([`Config/ApiKeys.ini.example`](Config/ApiKeys.ini.example) 참고)

이후 엔진의 HTTP 모듈이 요청 실패 시 **URL 전체를 로그에 남긴다**는 것을 발견했습니다. OpenWeatherMap은 키를 URL 쿼리(`appid=`)로 받기 때문에 실패 로그에 키가 그대로 기록되고 있었습니다. 코드에서 키를 찍지 않는 것만으로는 부족하다는 걸 알게 되어, `LogHttp` 로그 레벨을 올리고 기존 로그를 정리했습니다.

---

## 🔧 트러블슈팅

### ① 정산 창 수익과 엔딩 엽전이 다르게 집계됨

| | 내용 |
|---|---|
| **문제** | 같은 음식을 팔았는데 엔딩 엽전과 정산 창 수익이 달랐음 (냉면 특급: 엔딩 엽전 53 / 정산 창 40) |
| **원인** | 집계 경로가 둘로 나뉘어 있었음. 엔딩 엽전은 C++ `ExecuteSale`(실제 낸 음식 + 팁 + 날씨 배율)에서, 정산 창 수익은 블루프린트의 손님 퇴장 처리(주문한 음식의 기본가만)에서 더하고 있었음 |
| **해결** | 집계를 `ExecuteSale` 한 곳으로 통합 — 엔딩 엽전과 일일 수익을 같은 값으로 같은 시점에 갱신 |
| **결과** | 생선국 34 + 물회(특급) 43 + 생선국 34 = 정산 창 수익 111 = 엔딩 엽전 증가량 111 |

<!-- 수정 후 정산 창 + HUD 캡처 -->

### ② 1일 차 날씨 아이콘이 실제 기온과 다르게 표시됨

| | 내용 |
|---|---|
| **문제** | 실제 기온이 24도인데 1일 차 아이콘이 '추움'으로 표시됨 |
| **원인** | HTTP 요청은 비동기인데, UI가 응답 도착 전에 생성되면서 초기값 0도를 읽어 '추움'으로 그림. 몇백 ms 뒤 24도가 도착해도 아이콘은 다시 그려지지 않음 |
| **해결** | 응답 처리가 끝나면 `OnWeatherDataReadyDelegate`를 브로드캐스트하고, UI가 이를 구독해 아이콘을 다시 그리도록 변경. 실패 시에도 기본값으로 브로드캐스트 |
| **결과** | 1일 차 아이콘이 실제 기온과 일치 |

---

## 📁 소스 구성

```
Source/GhostRestaurant/
├─ GhostRestaurant.Build.cs        모듈 의존성 (HTTP, Json, Paper2D, UMG …)
├─ Public/  ·  Private/
│   ├─ APIManager                  날씨 API · 일차별 기온 · 날씨 판정 · OpenAI 상인 대화
│   ├─ GhostRestaurantGameInstance 맵 이동에도 유지되는 진행 데이터 · 엔딩 판정 · 초기화
│   ├─ GhostRestaurantDataTable    FItemPriceData · FInventorySlot · 열거형
│   ├─ MyPlayer                    구매 · 판매 정산 · 엽전
│   ├─ InventoryComponent          인벤토리 추가 · 제거 · 재료 보유 확인
│   ├─ QuickSlotWidget             완성 요리 퀵슬롯
│   ├─ Interactable                상호작용 인터페이스
│   └─ MenuGameMode                메인 메뉴 게임 모드
Config/
└─ ApiKeys.ini.example             API 키 설정 샘플 (실제 키는 저장소에 포함하지 않음)
```
<!-- 
---

## 💭 회고 -->

<!-- 직접 작성할 부분. 소재 후보:
- 언리얼 엔진 첫 사용, Blueprint와 C++을 함께 쓰며 어디까지를 C++로 둘지 정한 기준
- 드라이브로 파일을 주고받다 9/22 팀원 업데이트에 내 작업이 덮여 다시 적용했던 경험
  → 버전 관리와 작업 범위 확인의 필요성 (이후 웹 팀 프로젝트에서 Git 취합을 맡게 된 계기)
- 기획서에 없는 기능은 따로 표시하고 기획서 수정안을 함께 작성한 방식
- 코엑스 전시를 위해 다른 PC·오프라인에서도 동작하도록 준비한 API 실패 처리
- 아쉬운 점: 기획서의 일차별 테이블 확장(1자리 → 3자리) 미구현 등
- 데이터 정합성, 비동기 처리, 외부 API 장애 대응은 웹/서버 개발에서도 그대로 만나는 문제였다
-->