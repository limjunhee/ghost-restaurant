// Fill out your copyright notice in the Description page of Project Settings.


#include "GhostRestaurantGameInstance.h"
#include "APIManager.h"

// 하루 끝날 때 0으로 초기화하는 함수
void UGhostRestaurantGameInstance::ResetDailyStats()
{
    Daily_CollectedWood = 0;
    Daily_StolenWood = 0;
    Daily_FoodsSold = 0;
    Daily_Revenue = 0;
}

// 새 게임 시작 시 진행 데이터를 한 번에 초기화
// 호출처: WBP_OptionsMenu(메뉴로 돌아가기) / 엔딩 화면(메인 메뉴로)
// 두 곳이 각자 초기화하면 한쪽만 고치는 실수가 나므로 반드시 이 함수를 경유할 것
void UGhostRestaurantGameInstance::ResetProgress()
{
    CurrentDay = 1;
    DiscoveredRecipes.Empty();
    KnownIngredients.Empty();
    SavedInventory.Empty();
    SeenTutorialIDs.Empty();
    EndingCoin = 0;
    CurrentMoney = 100;   // 0이 아니라 시작 자금 100으로 되돌린다
    ResetDailyStats();   // 일일 통계(수집 나무/매출 등)도 새 게임이므로 0으로

    // 날씨(APIManager 서브시스템)도 새 게임 기준으로 초기화 - 이전 판 온도가 1일 차에 남는 문제 수정
    if (UAPIManager* API = GetSubsystem<UAPIManager>())
    {
        API->ResetForNewGame();
    }

    // MasterVolume은 설정값이므로 건드리지 않음
}

// 엔딩 엽전 → 엔딩 종류 판정
// 문 닫은 주막은 조건 없는 기본값
EEndingType UGhostRestaurantGameInstance::GetEndingType() const
{
    if (EndingCoin >= EndingThreshold_Famous) return EEndingType::Famous;
    if (EndingCoin >= EndingThreshold_Local)  return EEndingType::Local;
    return EEndingType::Closed;
}
