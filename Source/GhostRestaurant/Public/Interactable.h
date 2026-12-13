#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Interactable.generated.h"

// 이 부분은 언리얼 시스템을 위한 것이니 그대로 두세요.
UINTERFACE(MinimalAPI)
class UInteractable : public UInterface
{
    GENERATED_BODY()
};

/**
 * 실제로 우리가 사용할 인터페이스 클래스입니다.
 */
class GHOSTRESTAURANT_API IInteractable
{
    GENERATED_BODY()

public:
    /** * 상호작용을 실행할 함수입니다.
     * 앞에 'virtual'을 붙여야 나무(Tree) 클래스에서 각자 다르게 구현할 수 있습니다.
     * '= 0'은 이 함수를 상속받는 곳에서 반드시 직접 내용을 채워야 한다는 뜻입니다.
     */
    virtual void Interact(AActor* Interactor) = 0;
};