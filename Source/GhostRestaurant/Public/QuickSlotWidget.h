#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Image.h"    // 추가
#include "Components/TextBlock.h" // 추가
#include "QuickSlotWidget.generated.h"

UCLASS()
class GHOSTRESTAURANT_API UQuickSlotWidget : public UUserWidget
{
    GENERATED_BODY()

protected:
    // meta = (BindWidget)은 이름을 똑같이 맞춰야 하지만, 
    // BlueprintReadOnly를 추가해야 블루프린트 그래프에서 변수로 쓸 수 있어!
    // BlueprintReadOnly를 추가하면 블루프린트 그래프에서 'Get' 변수로 쓸 수 있어!
    UPROPERTY(meta = (BindWidget), BlueprintReadOnly, Category = "UI")
    class UImage* SlotBG;
    // 아이템 아이콘도 블루프린트에서 접근 가능하게 변경
    UPROPERTY(meta = (BindWidget), BlueprintReadOnly, Category = "UI")
    class UImage* ItemIcon;

    UPROPERTY(meta = (BindWidget), BlueprintReadOnly, Category = "UI")
    class UTextBlock* CountText;

    // 특급 표시용 도장 텍스트
    UPROPERTY(meta = (BindWidget), BlueprintReadOnly, Category = "UI")
    class UTextBlock* Txt_SpecialMark;

    // 현재 슬롯 정보를 블루프린트에서도 알고 싶을 수 있으니 ReadWrite로 지정
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
    UTexture2D* CurrentIcon = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
    int32 CurrentCount = 0;

    // 아이템의 고유 ID(이름)를 기억할 변수
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
    FName CurrentItemID = NAME_None;

public:
    // 슬롯 내용 업데이트 (이미 구현됨)
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void UpdateSlot(FName NewItemID, UTexture2D* NewIcon, int32 NewCount);

    // 선택 효과 (이미 구현됨)
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void SetSelected(bool bIsSelected);

    // 현재 아이콘 가져오기
    UFUNCTION(BlueprintPure, Category = "Inventory")
    UTexture2D* GetIcon() const { return CurrentIcon; }

    // 현재 나무 개수를 다른 스크립트에서 읽을 수 있도록 추가함
    UFUNCTION(BlueprintPure, Category = "Inventory")
    int32 GetCurrentCount() const { return CurrentCount; }

    // 현재 아이템 ID를 다른 스크립트(블루프린트)에서 읽을 수 있도록 추가함
    UFUNCTION(BlueprintPure, Category = "Inventory")
    FName GetCurrentItemID() const { return CurrentItemID; }
};