#include "QuickSlotWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

void UQuickSlotWidget::UpdateSlot(FName NewItemID, UTexture2D* NewIcon, int32 NewCount)
{
    CurrentItemID = NewItemID;
    CurrentIcon = NewIcon;
    CurrentCount += NewCount;

    if (ItemIcon)
    {
        if (CurrentIcon != nullptr && CurrentCount > 0)
        {
            // --- [1. 아이템이 있을 때] ---
            ItemIcon->SetBrushFromTexture(CurrentIcon);

            // 선명하게 보이기 (알파값 1.0f)
            ItemIcon->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 1.0f));

            // 위젯 보이기
            ItemIcon->SetVisibility(ESlateVisibility::Visible);

            // 조리된 음식이 "특급"이면? -> 특급 텍스트 표시
            if (Txt_SpecialMark)
            {
                if (CurrentItemID.ToString().EndsWith(TEXT("_special")))
                {
                    Txt_SpecialMark->SetVisibility(ESlateVisibility::HitTestInvisible);
                }
                else
                {
                    Txt_SpecialMark->SetVisibility(ESlateVisibility::Collapsed);
                }
            }
        }
        else
        {
            // --- [2. 아이템이 없을 때 - 투명 처리] ---
            // 텍스처를 비우고
            ItemIcon->SetBrushFromTexture(nullptr);

            // 색상 알파값을 0으로 만들어서 완전히 투명하게! (이게 핵심)
            ItemIcon->SetColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 0.0f));

            // 아예 숨기기
            ItemIcon->SetVisibility(ESlateVisibility::Hidden);

            // 아이템이 슬롯에다 '알박기' 하지 않도록 초기화시킴
            CurrentItemID = NAME_None;  // 이름표 떼기
            CurrentIcon = nullptr;      // 아이콘 버리기
            CurrentCount = 0;           // 혹시 모를 마이너스 방지용 0 고정

            UE_LOG(LogTemp, Warning, TEXT("Icon is NULL!"));

            // 빈 슬롯이니까 특급 텍스트도 투명처리
            if (Txt_SpecialMark)
            {
                Txt_SpecialMark->SetVisibility(ESlateVisibility::Collapsed);
            }
        }
    }

    // 3. 개수 텍스트 처리
    if (CountText)
    {
        if (CurrentCount > 1)
        {
            CountText->SetText(FText::AsNumber(CurrentCount));
            CountText->SetVisibility(ESlateVisibility::HitTestInvisible);
        }
        else
        {
            // 1개거나 0개면 안 보이게
            CountText->SetVisibility(ESlateVisibility::Collapsed);
        }
    }
}

void UQuickSlotWidget::SetSelected(bool bIsSelected)
{
    // 슬롯 배경(SlotBG)이 있다면 배경색을 바꿔서 선택 표시를 하는 게 더 깔끔해!
    if (SlotBG)
    {
        if (bIsSelected)
        {
            // 선택됐을 때 배경을 약간 회색이나 노란색으로
            SlotBG->SetColorAndOpacity(FLinearColor(0.5f, 0.5f, 0.5f, 1.0f));
        }
        else
        {
            // 해제됐을 때 다시 하얀색(기본)으로
            SlotBG->SetColorAndOpacity(FLinearColor::White);
        }
    }
}