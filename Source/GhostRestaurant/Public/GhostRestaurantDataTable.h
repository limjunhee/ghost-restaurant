#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "GhostRestaurantDataTable.generated.h"

UENUM(BlueprintType)
enum class EWeatherState : uint8
{
    Normal      UMETA(DisplayName = "정상"),
    Hot         UMETA(DisplayName = "더움"),
    Cold        UMETA(DisplayName = "추움")
};

// 엔딩 종류 (엔딩 엽전 구간에 따라 결정)
// 판정은 UGhostRestaurantGameInstance::GetEndingType() 한 곳에서만 한다
UENUM(BlueprintType)
enum class EEndingType : uint8
{
    Closed      UMETA(DisplayName = "문 닫은 주막"),
    Local       UMETA(DisplayName = "동네 주막"),
    Famous      UMETA(DisplayName = "이름난 주막")
};

// ★★★★★아이템 데이터 테이블 구조체
USTRUCT(BlueprintType)
struct FItemPriceData : public FTableRowBase
{
    GENERATED_BODY()

public:
    // 게임 내 아이템 이름 (쌀, 소고기)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemData")
    FString ItemName; 

    // 아이템 카테고리 태그 (예: "식재료 · 약초 상인 판매")
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemData")
    FString ItemCategory;

    // [신규] 플레이버 텍스트 / 상세 설명 (예: "숲에서 채집할 수 있는 향긋한 버섯...")
    // * UI 출력용 텍스트이므로 FText 자료형 사용
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemData")
    FText FlavorText;

    // 기본 원가 (정수)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemData")
    int32 BasePrice; 

    // 더움 배율 (실수)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemData")
    float HotMultiplier; 

    // 추움 배율 (실수)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemData")
    float ColdMultiplier; 

    //식재료 이미지 담는 변수
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemData")
    UTexture2D* ItemImage; 

    //요리에 필요한 식재료의 ID & 개수를 담는 맵 변수
    // Key : 식재료의 이름 (ice, rice)
    // Value : 요구 개수
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemData")
    TMap<FName, int32> RequiredIngredients; 
};

// [인벤토리 슬롯 구조체](주머니 1칸)
USTRUCT(BlueprintType)
struct FInventorySlot
{
    GENERATED_BODY()

public:
    // 아이템 ID (Price_Table의 Row Name과 일치해야 함. 예: "rice")
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
    FName ItemID;

    // 소지 개수
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
    int32 Quantity;

    // 기본 생성자
    FInventorySlot()
    {
        ItemID = NAME_None;
        Quantity = 0;
    }

    // 값 초기화용 생성자
    FInventorySlot(FName InID, int32 InQuantity)
    {
        ItemID = InID;
        Quantity = InQuantity;
    }
};

// 튜토리얼 데이터 테이블 구조체
USTRUCT(BlueprintType)
struct FTutorialPageData : public FTableRowBase
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
    FText DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
    TArray<FText> Pages;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tutorial")
    TArray<UTexture2D*> PageImages;
};


// 헤더에 무거운 include를 끌어오지 않기 위한 전방 선언
class UPaperFlipbook;
class USoundBase;

// 귀신 손님 외형 1종 + 그 외형에 딸린 감정 사운드
// 외형과 소리를 한 덩어리로 묶어, 인덱스가 어긋나 남성 귀신이 여성 목소리를 내는 사고를 구조적으로 차단
USTRUCT(BlueprintType)
struct FGhostVariant
{
    GENERATED_BODY()

public:
    // 스폰 시 Sprite 컴포넌트에 적용할 플립북
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GhostVariant")
    UPaperFlipbook* Flipbook = nullptr;

    // 지연 2단계 진입 시 재생 (60초 기준 30초)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GhostVariant")
    USoundBase* Delay2Sound = nullptr;

    // 분노 진입 시 재생 (60초 기준 50초)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "GhostVariant")
    USoundBase* AngrySound = nullptr;
};