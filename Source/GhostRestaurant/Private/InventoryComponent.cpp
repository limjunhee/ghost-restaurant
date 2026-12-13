#include "InventoryComponent.h"
#include "GhostRestaurantGameInstance.h"
#include "Kismet/GameplayStatics.h"

UInventoryComponent::UInventoryComponent()
{
    // 인벤토리는 매 프레임 업데이트(Tick)될 필요가 없음
    PrimaryComponentTick.bCanEverTick = false;
}

void UInventoryComponent::AddItem(FName ItemID, int32 AmountToAdd)
{
    if (UGhostRestaurantGameInstance* GI = GetGI())
    {
        GI->KnownIngredients.Add(ItemID);   // ← 반드시 맨 앞
    }

    if (AmountToAdd <= 0) return; // 0개 이하는 무시함

    // 1. 이미 주머니에 같은 아이템이 있는지 배열을 훑어봄
    for (int32 i = 0; i < InventorySlots.Num(); ++i)
    {
        if (InventorySlots[i].ItemID == ItemID)
        {
            // 이미 있으면 기존 칸에 개수만 더해주고 함수를 끝내기
            InventorySlots[i].Quantity += AmountToAdd;
            return;
        }
    }

    // 2. 주머니에 없던 새로운 아이템이면, 새 칸을 만들어서 맨 뒤에 추가하기
    InventorySlots.Add(FInventorySlot(ItemID, AmountToAdd));
}

bool UInventoryComponent::RemoveItem(FName ItemID, int32 AmountToRemove)
{
    if (AmountToRemove <= 0) return false;

    // 배열을 돌면서 뺄 아이템이 있는지 찾음
    for (int32 i = 0; i < InventorySlots.Num(); ++i)
    {
        if (InventorySlots[i].ItemID == ItemID)
        {
            // 내가 가진 개수가 빼려는 개수보다 같거나 많을 때만 성공
            if (InventorySlots[i].Quantity >= AmountToRemove)
            {
                InventorySlots[i].Quantity -= AmountToRemove;

                // 만약 빼고 나서 개수가 0이 되었다면, 그 빈 칸(슬롯) 자체를 지워버림
                if (InventorySlots[i].Quantity == 0)
                {
                    InventorySlots.RemoveAt(i);
                }
                return true; // 성공적으로 지워짐
            }
            else
            {
                return false; // 가진 것보다 더 많이 빼려고 하면 실패
            }
        }
    }
    return false; // 아이템 자체가 없으면 실패
}

bool UInventoryComponent::HasEnoughIngredients(const TMap<FName, int32>& RequiredIngredients)
{
    // 요구하는 재료 목록(Map)을 하나씩 확인
    for (const auto& Elem : RequiredIngredients)
    {
        FName NeededItem = Elem.Key;     // 필요한 재료 ID (예: "rice")
        int32 NeededAmount = Elem.Value; // 필요한 개수 (예: 1)

        bool bFoundAndEnough = false;

        // 내 인벤토리 슬롯을 하나하나 확인함
        for (int32 i = 0; i < InventorySlots.Num(); ++i)
        {
            if (InventorySlots[i].ItemID == NeededItem)
            {
                if (InventorySlots[i].Quantity >= NeededAmount)
                {
                    bFoundAndEnough = true; // 재료의 개수가 충분함.
                }
                break; // 이 재료는 찾았으니 다음 재료 검사
            }
        }

        // 만약 단 하나의 재료라도 없거나 부족하다면? 즉시 false로 반환함.
        if (!bFoundAndEnough)
        {
            return false;
        }
    }

    // 모든 재료 검사를 무사히 통과했다면? true로 반환함.
    return true;
}

UGhostRestaurantGameInstance* UInventoryComponent::GetGI() const
{
    return Cast<UGhostRestaurantGameInstance>(UGameplayStatics::GetGameInstance(this));
}

void UInventoryComponent::DiscoverRecipe(FName RecipeID)
{
    if (UGhostRestaurantGameInstance* GI = GetGI())
    {
        GI->DiscoveredRecipes.Add(RecipeID);
    }
}

bool UInventoryComponent::IsRecipeDiscovered(FName RecipeID) const
{
    const UGhostRestaurantGameInstance* GI = GetGI();
    return GI && GI->DiscoveredRecipes.Contains(RecipeID);
}

bool UInventoryComponent::IsIngredientKnown(FName IngredientID) const
{
    const UGhostRestaurantGameInstance* GI = GetGI();
    return GI && GI->KnownIngredients.Contains(IngredientID);
}