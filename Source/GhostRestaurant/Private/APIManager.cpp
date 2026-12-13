#include "APIManager.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Json.h"
#include "JsonUtilities.h"
#include "Engine/Engine.h"
#include "Misc/ConfigCacheIni.h" // FConfigFile (API 키 파일 읽기)
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"   // 디버그 표시용 콘솔 변수
#include "GhostRestaurantDataTable.h"

// 통신 실패 / 키 오류 시 상인이 대신 할 대사.
// 전시 중 인터넷이 끊기거나 API 키가 만료돼도 대화창이 멈추지 않게 하기 위한 것이다.
// ※ 문구는 임시다. 게임 말투에 맞게 고쳐 쓸 것.
// 날씨/AI 디버그를 화면에 표시할지. 기본 꺼짐.
// 콘솔(` 키)에서  gr.ApiDebug 1  로 켜고  gr.ApiDebug 0  으로 끈다.
// 로그(UE_LOG)는 이 값과 무관하게 항상 남으므로, 전시 빌드는 기본값 그대로 두면 된다.
static TAutoConsoleVariable<int32> CVarApiDebug(
	TEXT("gr.ApiDebug"),
	0,
	TEXT("1이면 날씨/온도/AI 응답을 화면에 표시한다. 0이면 출력 로그에만 남긴다."),
	ECVF_Default);

// 콘솔 변수가 켜져 있을 때만 화면에 표시
static void ShowApiDebug(const FString& Msg, const FColor& Color, float Duration = 15.f)
{
	if (GEngine && CVarApiDebug.GetValueOnGameThread() != 0)
	{
		GEngine->AddOnScreenDebugMessage(-1, Duration, Color, Msg);
	}
}

// 날씨 상태 → 한글 표기 (로그 가독용)
static const TCHAR* WeatherStateToText(EWeatherState State)
{
	switch (State)
	{
	case EWeatherState::Hot:  return TEXT("더움");
	case EWeatherState::Cold: return TEXT("추움");
	default:                  return TEXT("정상");
	}
}

static const TCHAR* GOfflineMerchantLines[] = {
	TEXT("...어허, 오늘은 영 말이 안 나오는구먼. 다음에 또 들르시게."),
	TEXT("미안하네. 지금은 통 정신이 없어서 말이지."),
	TEXT("허허, 목이 잠겼네. 물건이나 둘러보고 가시게.")
};

void UAPIManager::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// 통신 결과가 도착하기 전에 UI가 온도를 읽어도 말이 되는 값이 되도록 먼저 채운다.
	// 이게 없으면 0도(= Cold 판정)로 시작하고, 통신이 실패하면 0도가 그대로 남는다.
	CurrentRealTemp = DefaultTempWithoutKey;
	BaseRealTemp = DefaultTempWithoutKey;

	// API 키는 소스 코드가 아니라 Config/ApiKeys.ini 에서 읽는다 (키 유출 방지)
	LoadApiKeys();
	
	// 게임이 켜지자마자 자동으로 실행하고 싶은 게 있다면 여기에 적을 것
	RequestWeather(); 
}

void UAPIManager::Deinitialize()
{
	Super::Deinitialize();
}

// ==========================================
// 0. API 키 로드 (Config/ApiKeys.ini)
// ==========================================
void UAPIManager::LoadApiKeys()
{
	WeatherApiKey.Reset();
	OpenAIApiKey.Reset();

	// 1순위: <프로젝트>/Config/ApiKeys.ini, 2순위: <프로젝트>/ApiKeys.ini
	const TArray<FString> Candidates = {
		FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("ApiKeys.ini")),
		FPaths::Combine(FPaths::ProjectDir(), TEXT("ApiKeys.ini"))
	};

	for (const FString& Path : Candidates)
	{
		if (!FPaths::FileExists(Path)) continue;

		FConfigFile KeyFile;
		KeyFile.Read(Path);
		KeyFile.GetString(TEXT("Keys"), TEXT("OpenWeatherMap"), WeatherApiKey);
		KeyFile.GetString(TEXT("Keys"), TEXT("OpenAI"), OpenAIApiKey);
		WeatherApiKey.TrimStartAndEndInline();
		OpenAIApiKey.TrimStartAndEndInline();

		// 키 값 자체는 로그에 남기지 않는다
		UE_LOG(LogTemp, Log, TEXT("[APIManager] API 키 파일 로드: %s (날씨 키 %s / OpenAI 키 %s)"), *Path,
			WeatherApiKey.IsEmpty() ? TEXT("없음") : TEXT("있음"),
			OpenAIApiKey.IsEmpty() ? TEXT("없음") : TEXT("있음"));
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("[APIManager] ApiKeys.ini 를 찾지 못했습니다. 날씨는 기본 온도, 상인 AI 대화는 비활성으로 동작합니다."));
}

// ==========================================
// 1. 날씨 API 구현부 (OpenWeatherMap)
// ==========================================
void UAPIManager::RequestWeather()
{
	// 키가 없으면 통신하지 않고 기본 온도(정상 날씨)로 진행 — 게임이 멈추지 않게
	if (WeatherApiKey.IsEmpty())
	{
		CurrentRealTemp = DefaultTempWithoutKey;
		BaseRealTemp = DefaultTempWithoutKey;
		UE_LOG(LogTemp, Warning, TEXT("[APIManager] 날씨 API 키 없음 → 기본 온도 %d도 사용"), DefaultTempWithoutKey);
		OnWeatherDataReadyDelegate.Broadcast();
		return;
	}

	FHttpRequestRef Request = FHttpModule::Get().CreateRequest();
	Request->OnProcessRequestComplete().BindUObject(this, &UAPIManager::OnWeatherResponseReceived);

	const FString& ApiKey = WeatherApiKey; // Config/ApiKeys.ini 의 [Keys] OpenWeatherMap
	FString TargetCity = TEXT("Anyang,KR");
	FString URL = FString::Printf(TEXT("https://api.openweathermap.org/data/2.5/weather?q=%s&appid=%s&units=metric"), *TargetCity, *ApiKey);

	Request->SetURL(URL);
	Request->SetVerb(TEXT("GET"));
	Request->SetTimeout(10.0f);   // 인터넷이 없을 때 오래 매달리지 않게
	Request->ProcessRequest();
}

void UAPIManager::OnWeatherResponseReceived(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	bool bParsed = false;   // 통신 + 파싱까지 모두 성공했는지

	if (bWasSuccessful && Response.IsValid())
	{
		FString JsonString = Response->GetContentAsString();
		TSharedPtr<FJsonObject> JsonObject;
		TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);

		if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
		{
			const TArray<TSharedPtr<FJsonValue>>* WeatherArray;
			if (JsonObject->TryGetArrayField(TEXT("weather"), WeatherArray) && WeatherArray->Num() > 0)
			{
				FString CurrentWeather = (*WeatherArray)[0]->AsObject()->GetStringField(TEXT("main"));
				UE_LOG(LogTemp, Log, TEXT("[APIManager] 현재 날씨: %s"), *CurrentWeather);
				ShowApiDebug(FString::Printf(TEXT("현재 날씨: %s"), *CurrentWeather), FColor::Green);
			}

			const TSharedPtr<FJsonObject>* MainObj;
			if (JsonObject->TryGetObjectField(TEXT("main"), MainObj))
			{
				double CurrentTemp = (*MainObj)->GetNumberField(TEXT("temp"));

				// 블루프린트에서 쓰기 편하게 반올림하여 정수(int32)로 저장
				CurrentRealTemp = FMath::RoundToInt(CurrentTemp);

				// 1일차 온도 저장(백업)
				BaseRealTemp = CurrentRealTemp;

				UE_LOG(LogTemp, Log, TEXT("[APIManager] 실시간 온도 %d도 저장"), CurrentRealTemp);
				ShowApiDebug(FString::Printf(TEXT("API 실시간 온도: %d도 저장 완료"), CurrentRealTemp), FColor::Green);
				bParsed = true;
			}
		}
	}

	// 실패 경로 — 키가 없을 때와 같은 기본 온도로 맞춘다.
	// bWasSuccessful=false(인터넷 없음/타임아웃), JSON 파싱 실패, 응답 형식 불일치를 모두 여기서 받는다.
	if (!bParsed)
	{
		CurrentRealTemp = DefaultTempWithoutKey;
		BaseRealTemp = DefaultTempWithoutKey;
		UE_LOG(LogTemp, Warning, TEXT("[APIManager] 날씨 통신/파싱 실패 → 기본 온도 %d도 사용"), DefaultTempWithoutKey);
		ShowApiDebug(FString::Printf(TEXT("날씨 통신 실패 → 기본 온도 %d도"), DefaultTempWithoutKey), FColor::Orange);
	}

	// 성공이든 실패든 정확히 한 번만 쏜다. 안 쏘면 구독 중인 UI가 영구히 갱신되지 않는다.
	OnWeatherDataReadyDelegate.Broadcast();
}

void UAPIManager::CalculateDailyTemp(int32 InCurrentDay)
{
	// 1일 차일때 API로 받아온 안양시 온도를 그대로 사용
	if (InCurrentDay == 1)
	{
		CurrentRealTemp = BaseRealTemp;
	}
	// 2일 차 이상이라면, 원본 온도에서 -10, 0, +10 중 하나를 랜덤 변동 적용
	else
	{
		// 1. 변동 폭 후보군을 배열로 선언함
		TArray<int32> TempOffsets = { -20, 0, 20 };

		// 2. 0, 1, 2 중 랜덤한 인덱스를 하나 뽑고
		int32 RandomIndex = FMath::RandRange(0, TempOffsets.Num() - 1);

		// 3. 뽑힌 인덱스에 해당하는 값을 기준 온도에 연산.
		int32 SelectedOffset = TempOffsets[RandomIndex];
		CurrentRealTemp = BaseRealTemp + SelectedOffset;
	}

	// 날짜별 이력 확인용. 온도만으로는 "같은 날씨가 연달아 나왔는지" 판단이 어려우므로
	// 더움/추움/정상 판정과 직전 날 프리셋을 함께 남긴다.
	// (오늘 프리셋은 이 시점 이후 블루프린트에서 정해지므로 LogTodayWeatherPreset 로 따로 확인한다.)
	const EWeatherState TodayState = GetCurrentWeatherState();
	UE_LOG(LogTemp, Log, TEXT("[APIManager] %d일 차 기온 %d도 → %s (직전 프리셋: %s)"),
		InCurrentDay, CurrentRealTemp, WeatherStateToText(TodayState),
		TargetUDSWeather.IsEmpty() ? TEXT("없음") : *TargetUDSWeather);

	ShowApiDebug(FString::Printf(TEXT("[%d일 차] %d도 / %s"), InCurrentDay, CurrentRealTemp, WeatherStateToText(TodayState)),
		FColor::Magenta, 10.f);
}

void UAPIManager::ResetForNewGame()
{
	// 1일 차 원본 온도(API 값)로 복구. 다음 날부터는 CalculateDailyTemp가 다시 변동을 적용한다
	CurrentRealTemp = BaseRealTemp;

	// 이전 판 날씨 프리셋 제거 → 게임을 처음 켰을 때와 같은 1일 차 상태
	TargetUDSWeather.Empty();

	// 날씨 아이콘 등 구독 중인 UI 갱신
	OnWeatherDataReadyDelegate.Broadcast();

	UE_LOG(LogTemp, Log, TEXT("[APIManager] 새 게임: 날씨 초기화 (%d도)"), CurrentRealTemp);
}

// ==========================================
// 2. OpenAI API 구현부 (GPT 대화)
// ==========================================
void UAPIManager::SendMessageToOpenAI(FString UserMessage, FString Persona)
{
	// 키가 없으면 통신하지 않고 안내 문구로 답한다 (대화창이 응답을 기다리며 멈추지 않게)
	if (OpenAIApiKey.IsEmpty())
	{
		UE_LOG(LogTemp, Warning, TEXT("[APIManager] OpenAI 키 없음 → AI 대화 생략"));
		OnOpenAIResponseDelegate.Broadcast(TEXT("(지금은 이야기를 나눌 수 없습니다.)"));
		return;
	}

	FHttpRequestRef Request = FHttpModule::Get().CreateRequest();
	Request->OnProcessRequestComplete().BindUObject(this, &UAPIManager::OnOpenAIResponseReceived);

	Request->SetURL(TEXT("https://api.openai.com/v1/chat/completions"));
	Request->SetVerb(TEXT("POST"));

	const FString& ApiKey = OpenAIApiKey; // Config/ApiKeys.ini 의 [Keys] OpenAI
	Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *ApiKey));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));

	TSharedPtr<FJsonObject> JsonObject = MakeShareable(new FJsonObject());
	JsonObject->SetStringField(TEXT("model"), TEXT("gpt-4o-mini"));

	//AI 페르소나(프롬프트) 부여
	TArray<TSharedPtr<FJsonValue>> MessagesArray;
	TSharedPtr<FJsonObject> SystemMessage = MakeShareable(new FJsonObject());
	SystemMessage->SetStringField(TEXT("role"), TEXT("system"));

	SystemMessage->SetStringField(TEXT("content"), Persona); //상인 블루프린트(BP_MerchantBase)의 자식 노드를 만들어서 Persona를 따로 설정할 수 있음.
	MessagesArray.Add(MakeShareable(new FJsonValueObject(SystemMessage)));

	TSharedPtr<FJsonObject> MessageObject = MakeShareable(new FJsonObject());
	MessageObject->SetStringField(TEXT("role"), TEXT("user"));
	MessageObject->SetStringField(TEXT("content"), UserMessage);
	MessagesArray.Add(MakeShareable(new FJsonValueObject(MessageObject)));

	JsonObject->SetArrayField(TEXT("messages"), MessagesArray);

	FString RequestBody;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&RequestBody);
	FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer);

	Request->SetContentAsString(RequestBody);
	Request->SetTimeout(8.0f);   // 생성형 응답이라 날씨보다 넉넉하게
	Request->ProcessRequest();
}

void UAPIManager::OnOpenAIResponseReceived(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful)
{
	// 통신 자체가 실패한 경우 (인터넷 없음 / DNS 실패 / 타임아웃)
	if (!bWasSuccessful || !Response.IsValid())
	{
		UE_LOG(LogTemp, Warning, TEXT("[APIManager] OpenAI 통신 실패 → 대체 대사 출력"));
		OnOpenAIResponseDelegate.Broadcast(GetOfflineMerchantLine());
		return;
	}

	const int32 ResponseCode = Response->GetResponseCode();

	FString JsonString = Response->GetContentAsString();
	TSharedPtr<FJsonObject> JsonObject;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonString);

	if (FJsonSerializer::Deserialize(Reader, JsonObject) && JsonObject.IsValid())
	{
		const TArray<TSharedPtr<FJsonValue>>* ChoicesArray;
		if (JsonObject->TryGetArrayField(TEXT("choices"), ChoicesArray) && ChoicesArray->Num() > 0)
		{
			TSharedPtr<FJsonObject> ChoiceObj = (*ChoicesArray)[0]->AsObject();
			const TSharedPtr<FJsonObject>* MessageObj;

			if (ChoiceObj.IsValid() && ChoiceObj->TryGetObjectField(TEXT("message"), MessageObj))
			{
				FString AIResponse = (*MessageObj)->GetStringField(TEXT("content"));
				AIResponse.TrimStartAndEndInline();

				if (!AIResponse.IsEmpty())
				{
					UE_LOG(LogTemp, Log, TEXT("[APIManager] AI 상인: %s"), *AIResponse);
					ShowApiDebug(FString::Printf(TEXT("AI 상인: %s"), *AIResponse), FColor::Yellow, 20.f);
					OnOpenAIResponseDelegate.Broadcast(AIResponse);   // 블루프린트 쪽으로 AI 답변 전달
					return;   // 정상 경로는 여기서 끝
				}
			}
		}
	}

	// 200이 아니거나(401 키 오류 / 429 한도 초과 / 400 요청 오류 등),
	// 응답 형식이 예상과 다르거나, 내용이 빈 경우.
	// 응답 본문에는 키 관련 정보가 섞일 수 있으므로 상태 코드만 로그에 남긴다.
	UE_LOG(LogTemp, Warning, TEXT("[APIManager] OpenAI 응답 처리 실패 (HTTP %d) → 대체 대사 출력"), ResponseCode);
	OnOpenAIResponseDelegate.Broadcast(GetOfflineMerchantLine());
}

// 통신 실패 / 키 오류 시 상인 대사를 하나 골라 반환
FString UAPIManager::GetOfflineMerchantLine() const
{
	const int32 Count = UE_ARRAY_COUNT(GOfflineMerchantLines);
	if (Count <= 0)
	{
		return TEXT("...");
	}
	return FString(GOfflineMerchantLines[FMath::RandRange(0, Count - 1)]);
}

// [디버그용] 오늘 확정된 UDS 날씨 프리셋을 로그/화면에 남긴다.
// TargetUDSWeather 는 블루프린트에서 정해지므로 C++ 쪽에서 그 시점을 알 수 없다.
// 블루프린트에서 TargetUDSWeather 를 Set 한 직후에 이 노드를 한 번 연결해 두면
// 날짜별로 어떤 날씨가 나왔는지(= 같은 날씨가 연달아 나왔는지) 이력이 남는다.
// 연결하지 않아도 나머지 동작에는 영향이 없다.
void UAPIManager::LogTodayWeatherPreset() const
{
	const FString Preset = TargetUDSWeather.IsEmpty() ? TEXT("(비어 있음)") : TargetUDSWeather;

	UE_LOG(LogTemp, Log, TEXT("[APIManager] 오늘 날씨 프리셋: %s (온도 %d도 / %s)"),
		*Preset, CurrentRealTemp, WeatherStateToText(GetCurrentWeatherState()));

	ShowApiDebug(FString::Printf(TEXT("오늘 날씨: %s (%d도)"), *Preset, CurrentRealTemp), FColor::Cyan, 10.f);
}

// 온도 → 날씨 상태 판정 (판정 기준의 단일 원본)
// 기준을 바꾸려면 여기 한 곳만 고치면 됨.
EWeatherState UAPIManager::GetCurrentWeatherState() const
{
	if (CurrentRealTemp >= 30) return EWeatherState::Hot;
	if (CurrentRealTemp <= 10) return EWeatherState::Cold;
	return EWeatherState::Normal;
}
