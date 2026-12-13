// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Engine/GameInstance.h"
#include "GhostRestaurantDataTable.h"
#include "GhostRestaurantGameInstance.generated.h"

/**
 * 
 */
UCLASS()
class GHOSTRESTAURANT_API UGhostRestaurantGameInstance : public UGameInstance
{
	GENERATED_BODY()
	
public:
	// 영업일 (1일 차부터 시작)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GameData")
	int32 CurrentDay = 1;

	// 맵 이동 시 인벤토리 내 아이템 상태(종류, 갯수) 유지를 도울 변수
	UPROPERTY(BlueprintReadWrite, Category = "GameData|Inventory")
	TArray<FInventorySlot> SavedInventory;


	// 이하는 숲, 주방 맵의 타이머 종료 시 보일 팝업창에 띄울 결과 변수들
	// 하루 동안 숲에서 캔 나무 / 호랑이에게 뺏긴 나무 / 판매한 음식 수 / 벌어들인 수익 (?냥) 을 뜻함
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DailyStats")
	int32 Daily_CollectedWood = 0; 

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DailyStats")
	int32 Daily_StolenWood = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DailyStats")
	int32 Daily_FoodsSold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "DailyStats")
	int32 Daily_Revenue = 0;

	UFUNCTION(BlueprintCallable, Category = "DailyStats")
	void ResetDailyStats(); // 하루 끝날 때 0으로 초기화하는 함수


	// 맵 이동시 레시피 발견 여부 유지하기 위해 선언
	UPROPERTY(BlueprintReadWrite, Category = "Recipe")
	TSet<FName> DiscoveredRecipes;

	// 맵 이동시 식재료 발견 여부 유지하기 위해 선언
	UPROPERTY(BlueprintReadWrite, Category = "Recipe")
	TSet<FName> KnownIngredients;
	
	// 맵이 이동되어도 볼륨을 일정하게 유지시키도록 인스턴스에 저장
	UPROPERTY(BlueprintReadWrite, Category = "Settings")
	float MasterVolume = 1.0f;

	// 튜토리얼 ESC 포커스 관련 선언
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
	TArray<FName> SeenTutorialIDs;

	// 엔딩 엽전 변수(엔딩 분기용, 기존 엽전과 다름에 주의)
	UPROPERTY(BlueprintReadWrite, Category = "Economy")
	int32 EndingCoin = 0;

	// 일반 엽전(재료 구매용). 맵 이동 시 액터가 파괴되어 초기화되던 문제로 GameInstance로 이관
	UPROPERTY(BlueprintReadWrite, Category = "Economy")
	int32 CurrentMoney = 100;

	// 엔딩 분기 임계값. 기준치 "이상"이면 해당 엔딩 달성 (300 → 동네 귀식당, 500 → 이름난 귀식당)
	UPROPERTY(BlueprintReadOnly, Category = "Ending")
	int32 EndingThreshold_Famous = 500;

	UPROPERTY(BlueprintReadOnly, Category = "Ending")
	int32 EndingThreshold_Local = 300;

	// 현재 엔딩 엽전으로 어떤 엔딩인지 판정. 블루프린트는 Switch on EEndingType으로 받으면 된다
	UFUNCTION(BlueprintPure, Category = "Ending")
	EEndingType GetEndingType() const;

	// 새 게임 시작을 위해 진행 데이터를 초기화 (설정값인 MasterVolume은 제외)
	UFUNCTION(BlueprintCallable, Category = "Progress")
	void ResetProgress();
};
