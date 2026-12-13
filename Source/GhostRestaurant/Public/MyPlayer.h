#pragma once

#include "CoreMinimal.h"
#include "PaperCharacter.h"
#include "PaperFlipbookComponent.h"
#include "QuickSlotWidget.h"
#include "Engine/DataTable.h"
#include "MyPlayer.generated.h"


class ABaseTree;
class AMyTiger;

// 열거형 - 플레이어의 아이템 소비(판매/서빙) 관련
UENUM(BlueprintType)
enum class ESaleType : uint8
{
    ServeToGhost   UMETA(DisplayName = "Serve To Ghost"),
    SellToMerchant UMETA(DisplayName = "Sell To Merchant")
};

UCLASS()
class GHOSTRESTAURANT_API AMyPlayer : public APaperCharacter
{
    GENERATED_BODY()

public:
    AMyPlayer();
    virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;
    virtual void Tick(float DeltaTime) override;

    UFUNCTION(BlueprintCallable, Category = "Inventory")
    int32 RemoveWoodItem(int32 AmountToRemove);

    // 호랑이 강탈 전용: 가진 나무가 모자라면 있는 만큼만 뺏음. 반환 = 실제로 뺏긴 개수
    // (RemoveWoodItem은 나무 상인 판매에서 "모자라면 0" 규칙으로 쓰이므로 따로 둠)
    int32 StealWoodItem(int32 AmountToSteal);

    void MoveRight(float Value);
    void Interact();
    void PlayAttackAnimation();
    void StopAttackAnimation();
    void StartChopAction();
    void SelectSlot(int32 SlotIndex);

    UFUNCTION(BlueprintCallable, Category = "Inventory")
    bool AddItemToQuickslot(FName ItemID, UTexture2D* ItemIcon, int32 Amount);

    void AcquireItem(UTexture2D* NewIcon, int32 Amount);

    // 팁 금액 (에디터에서 밸런싱 조정 가능)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Economy")
    int32 TipAmount = 5;

    // --- [스턴 관련 함수] ---
    void EndStun(); // 함수는 UPROPERTY 영향을 받지 않는 곳으로 이동

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerState")
    bool bIsNearRock;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerState")
    bool bIsHiding;

    bool bIsAttacking;

    UPROPERTY(BlueprintReadWrite, Category = "PlayerState")
    bool bIsStunned = false;

    UPROPERTY(VisibleAnywhere, BlueprintReadWrite, Category = "Interaction")
    ABaseTree* CurrentTargetTree;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "UI")
    TSubclassOf<class UUserWidget> HUDClass;

    UPROPERTY()
    class UUserWidget* MainHUD;

    UPROPERTY()
    TArray<class UQuickSlotWidget*> QuickSlotArray;

    // ★ 추가: 플레이어의 고정 X좌표를 저장할 변수
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "PlayerState")
    float FixedXValue = 0.0f;

    // --- [애니메이션 리소스] ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
    class UPaperFlipbook* IdleFlipbook;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
    class UPaperFlipbook* RunFlipbook;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
    class UPaperFlipbook* AttackFlipbook;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
    class UPaperFlipbook* RunRightFlipbook;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
    class UPaperFlipbook* RunLeftFlipbook; // 변수들끼리 모아둠

    // --- [애니메이션 리소스] --- 부분에 추가
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Animations")
    class UPaperFlipbook* HitFlipbook; // 피격 애니메이션 추가

    // --- [전투/상태 관련] ---
    // 호랑이가 호출할 함수
    UFUNCTION(BlueprintCallable, Category = "PlayerState")
    void PlayHitAnimation();

    // --- [UI 피드백 이벤트] --- (UI 18종 10단계, C++에서 호출 → BP_MyPlayer에서 구현)
    // 호랑이에게 맞은 직후 호출. StolenAmount = 실제로 뺏긴 나무 수(나무가 없었으면 0)
    UFUNCTION(BlueprintImplementableEvent, Category = "UI Feedback")
    void OnTigerAttacked(int32 StolenAmount);

    // 나무 채집 미니게임 성공 후, 나무가 퀵슬롯에 실제로 들어갔을 때만 호출
    UFUNCTION(BlueprintImplementableEvent, Category = "UI Feedback")
    void OnWoodAcquired(int32 Amount);

    int32 LastDirection = 1;
    int32 LastSelectedIndex = -1;

    UPROPERTY(EditAnywhere, Category = "Inventory")
    UTexture2D* WoodIcon;

    // 슬롯 단축키 함수
    void OnSlot1Pressed() { SelectSlot(0); }
    void OnSlot2Pressed() { SelectSlot(1); }
    void OnSlot3Pressed() { SelectSlot(2); }
    void OnSlot4Pressed() { SelectSlot(3); }
    void OnSlot5Pressed() { SelectSlot(4); }
    void OnSlot6Pressed() { SelectSlot(5); }
    void OnSlot7Pressed() { SelectSlot(6); }



    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool BuyItem(int32 Price);

    UFUNCTION(BlueprintCallable, Category = "Economy")
    void SellItem(int32 Price);

    // 일반 엽전 조회 (실제 값은 GameInstance에 있다)
    UFUNCTION(BlueprintPure, Category = "Economy")
    int32 GetCurrentMoney() const;

    // 귀신 서빙 대가로 엔딩 엽전을 적립 (기존 엽전과 완전히 분리된 자원)
    UFUNCTION(BlueprintCallable, Category = "Economy")
    void AddEndingCoin(int32 Amount);

    UFUNCTION(BlueprintPure, Category = "Economy")
    int32 GetEndingCoin() const;             // ← 신규 추가

    UFUNCTION(BlueprintCallable, Category = "Economy")
    bool ExecuteSale(ESaleType SaleType, FName ItemID, int32 Amount, UDataTable* PriceTable);

    // 내가 퀵슬롯에서 선택하고 있는 아이템을 반환
    UFUNCTION(BlueprintPure, Category = "Inventory")
    UQuickSlotWidget* GetCurrentSelectedSlot() const;

    // 내가 퀵슬롯에서 선택하고 있는 아이템이 손님 주문을 충족하는지 판정하기
    // '특급' → 상위 호환으로 허용
    UFUNCTION(BlueprintPure, Category = "Inventory")
    static bool DoesFoodMatchOrder(FName SlotItemID, FName WantedFoodID);

    // 퀵슬롯에서 특정 ID의 아이템을 지정된 개수만큼 뺌 (성공 시 true)
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    bool RemoveItemFromQuickslot(FName ItemID, int32 AmountToRemove);

    UPROPERTY(EditAnywhere, Category = "Sound")
    USoundBase* ChopSound;

protected:
    virtual void BeginPlay() override;
    void UpdateAnimation();

    FTimerHandle AttackTimerHandle;
    FTimerHandle MiniGameDelayTimer;
    void ShowMinigameWidget();
};