// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GhostRestaurantDataTable.h" // 구조체 정의 헤더
#include "InventoryComponent.generated.h"

class UGhostRestaurantGameInstance;

UCLASS( ClassGroup=(Custom), meta=(BlueprintSpawnableComponent) )
class GHOSTRESTAURANT_API UInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:	
    // 컴포넌트 생성자
    UInventoryComponent();

    // 내 주머니 배열 (블루프린트 위젯에서 UI 그릴 때 꺼내 쓰는 용도)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory")
    TArray<FInventorySlot> InventorySlots;

    // 아이템 획득 함수 (상점에서 구매 시 호출)
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    void AddItem(FName ItemID, int32 AmountToAdd);

    // 아이템 소모/판매/버리기 함수
    UFUNCTION(BlueprintCallable, Category = "Inventory")
    bool RemoveItem(FName ItemID, int32 AmountToRemove);

    // 요리 UI - 요리에 필요한 재료가 충분한지 한 번에 검수
    UFUNCTION(BlueprintPure, Category = "Inventory")
    bool HasEnoughIngredients(const TMap<FName, int32>& RequiredIngredients);

    // 발견한 레시피 ID 목록 (DT_FoodPrice의 Row Name)
    UFUNCTION(BlueprintPure, Category = "Recipe")
    bool IsIngredientKnown(FName IngredientID) const;

    // 이 레시피를 발견했는지 확인
    UFUNCTION(BlueprintPure, Category = "Recipes")
    bool IsRecipeDiscovered(FName RecipeID) const;

    // 레시피 발견 처리 (중복 추가 방지)
    UFUNCTION(BlueprintCallable, Category = "Recipes")
    void DiscoverRecipe(FName RecipeID);

private:
    UGhostRestaurantGameInstance* GetGI() const;
}; 