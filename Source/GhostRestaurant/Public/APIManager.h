// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Interfaces/IHttpRequest.h"
#include "GhostRestaurantDataTable.h" // EWeatherState 사용
#include "APIManager.generated.h"

//블루프린트로 데이터를 쏴줄 델리게이트 선언
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnOpenAIResponse, const FString&, ResponseText);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnWeatherDataReady);
UCLASS()
class GHOSTRESTAURANT_API UAPIManager : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	// (BeginPlay 역할) 서브시스템이 메모리에 올라갈 때 자동 실행
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	// 서브시스템이 사라질 때 실행
	virtual void Deinitialize() override;

	//블루프린트에서 참조하여 사용 가능한 현재 온도 변수 (블루프린트에서 수정 X)
	UPROPERTY(BlueprintReadOnly, Category = "API|Weather")
	int32 CurrentRealTemp;
	
	//1일 차 원본 온도를 안전하게 보관할 변수
	UPROPERTY(BlueprintReadOnly, Category = "API|Weather")
	int32 BaseRealTemp = 0;
	
	// 날씨 API 응답이 실제로 도착했을 때 브로드캐스트 (UI가 이걸 구독해서 재갱신함)
	UPROPERTY(BlueprintAssignable, Category = "API|Weather")
	FOnWeatherDataReady OnWeatherDataReadyDelegate;

	// [날씨 API 전용] 온도 정보 요청
	UFUNCTION(BlueprintCallable, Category = "API|Weather")
	void RequestWeather();

	// 영업일(CurrentDay)을 넘겨받아 온도를 재계산하는 함수
	UFUNCTION(BlueprintCallable, Category = "API|Weather")
	void CalculateDailyTemp(int32 InCurrentDay);

	// 새 게임 시작 시 날씨 상태를 1일 차 기준으로 되돌린다 (ResetProgress에서 호출)
	// 서브시스템은 게임이 켜져 있는 동안 계속 살아 있으므로, 이걸 안 하면 이전 판 마지막 날 온도가 남는다
	UFUNCTION(BlueprintCallable, Category = "API|Weather")
	void ResetForNewGame();

	// 현재 온도를 날씨 상태로 변환. 판정 기준의 단일 원본이다.
	// 30도 이상 더움 / 10도 이하 추움 / 그 외 정상
	// BFL_WeatherUtility의 CheckWeatherState도 이 함수를 호출하도록 통일할 것
	UFUNCTION(BlueprintPure, Category = "API|Weather")
	EWeatherState GetCurrentWeatherState() const;

	// [디버그용] 오늘 확정된 UDS 날씨 프리셋을 로그/화면에 남긴다.
	// 블루프린트에서 TargetUDSWeather 를 Set 한 직후에 연결할 것 (선택 사항)
	UFUNCTION(BlueprintCallable, Category = "API|Weather")
	void LogTodayWeatherPreset() const;

	// 하루 동안 모든 맵이 공유할 UDS 날씨 프리셋 이름 (예: "Snow", "Rain")
	// 숲 - 시장 - 주방의 날씨가 다르게 나타나는 불상사를 막기 위함
	UPROPERTY(BlueprintReadWrite, Category = "API|Weather")
	FString TargetUDSWeather;

	// [OpenAI API 전용]
	UFUNCTION(BlueprintCallable, Category = "API|AI")
	void SendMessageToOpenAI(FString UserMessage, FString Persona);

	UPROPERTY(BlueprintAssignable, Category = "API|AI")//블루프린트에서 바인딩할 수 있는 이벤트 변수
	FOnOpenAIResponse OnOpenAIResponseDelegate;

private:

	// Config/ApiKeys.ini 에서 키를 읽어 아래 두 변수에 저장 (Initialize에서 호출)
	void LoadApiKeys();

	// 통신 실패 / 응답 파싱 실패 시 상인이 대신 할 대사를 반환
	FString GetOfflineMerchantLine() const;

	// API 키 (소스 코드에 직접 쓰지 않음). 비어 있으면 해당 API 호출을 생략한다.
	FString WeatherApiKey;
	FString OpenAIApiKey;

	// 날씨 키가 없을 때 쓸 기본 온도 (10~30도 사이 = 정상 날씨)
	static constexpr int32 DefaultTempWithoutKey = 20;

	// 콜백 함수, 각각의 통신 완료를 받아옴
	void OnWeatherResponseReceived(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
	void OnOpenAIResponseReceived(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bWasSuccessful);
};