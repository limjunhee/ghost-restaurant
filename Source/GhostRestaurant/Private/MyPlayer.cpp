#include "MyPlayer.h"
#include "PaperFlipbookComponent.h"
#include "PaperSpriteComponent.h"
#include "Components/InputComponent.h"
#include "Components/AudioComponent.h"
#include "PaperFlipbook.h"
#include "BaseTree.h"
#include "MyTiger.h"
#include "Engine/Engine.h"
#include "Components/CanvasPanelSlot.h" // 혹시 모르니 이것도 추가
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h" // GetAllActorsOfClass를 쓰기 위해 필요!
#include "UObject/ConstructorHelpers.h"
#include "Blueprint/UserWidget.h" // UI 생성을 위해 필수
#include "GameFramework/CharacterMovementComponent.h" // 무브먼트 컴포넌트를 조종하기 위함
#include "GhostRestaurantDataTable.h"// FItemPriceData를 쓰기 위해 추가
#include "GhostRestaurantGameInstance.h" // 엔딩 엽전을 GameInstance에 보관하기 위해 추가
#include "APIManager.h" // 날씨 보정(GetCurrentWeatherState)을 쓰기 위해 추가

// GameInstance 접근 헬퍼 (엽전/엔딩 엽전은 레벨을 넘어 유지되어야 하므로 GameInstance에 보관한다)
// 캐스트 실패 시 nullptr을 반환하므로 호출부에서 반드시 널 체크할 것
static UGhostRestaurantGameInstance* GetGI_Local(const UObject* WorldCtx)
{
    return Cast<UGhostRestaurantGameInstance>(UGameplayStatics::GetGameInstance(WorldCtx));
}



AMyPlayer::AMyPlayer()
{
    bIsNearRock = false;
    bIsHiding = false;
    bIsAttacking = false;
    bUseControllerRotationYaw = false;
    CurrentTargetTree = nullptr;

    // ★ 추가: 이동할 때 몸통이 90도로 휙 도는(얇아지는) 현상 완벽 차단.
    GetCharacterMovement()->bOrientRotationToMovement = false;

    // 공격 애니메이션 리소스 로드
    static ConstructorHelpers::FObjectFinder<UPaperFlipbook> AttackAsset(TEXT("/Game/_Images/Player/FB_Player_Attack"));
    if (AttackAsset.Succeeded())
    {
        AttackFlipbook = AttackAsset.Object;
    }
    static ConstructorHelpers::FObjectFinder<UPaperFlipbook> HitAsset(TEXT("/Game/_Images/ch_hit_Flipbook"));
    if (HitAsset.Succeeded())
    {
        HitFlipbook = HitAsset.Object;
    }
}

void AMyPlayer::BeginPlay()
{
    Super::BeginPlay();

    // 0. 내 현재 X 위치를 먼저 저장 (이게 기준점이 됨)
    FixedXValue = GetActorLocation().X;

    // 1. HUD 클래스 할당 여부 확인
    if (!HUDClass)
    {
        GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Red, TEXT("로그: BP_MyPlayer에서 HUDClass가 할당되지 않았습니다!"));
        GEngine->AddOnScreenDebugMessage(-1, 5.f, FColor::Yellow, TEXT("BeginPlay Start!"));
        return;
    }

    // 2. 위젯 생성
    MainHUD = CreateWidget<UUserWidget>(GetWorld(), HUDClass);

    if (MainHUD)
    {
        MainHUD->AddToViewport();
        GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Cyan, TEXT("로그: HUD 생성 및 뷰포트 추가 성공!"));

        QuickSlotArray.Empty();

        // 3. 슬롯 찾기 로그 시작
        for (int32 i = 1; i <= 7; ++i)
        {
            FString SlotName = FString::Printf(TEXT("Slot_%d"), i);

            // GetWidgetFromName으로 위젯을 찾습니다.
            UWidget* FoundWidget = MainHUD->GetWidgetFromName(*SlotName);

            if (FoundWidget)
            {
                // 찾긴 했는데 클래스 타입이 맞는지 확인
                UQuickSlotWidget* Slot = Cast<UQuickSlotWidget>(FoundWidget);
                if (Slot)
                {
                    QuickSlotArray.Add(Slot);
                    Slot->UpdateSlot(NAME_None, nullptr, 0);
                    UE_LOG(LogTemp, Warning, TEXT("성공: %s 슬롯을 찾아서 배열에 넣었습니다."), *SlotName);
                }
                else
                {
                    // 위젯은 있는데 클래스 타입이 UQuickSlotWidget이 아닐 때
                    GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Orange, FString::Printf(TEXT("에러: %s가 QuickSlotWidget 타입이 아닙니다!"), *SlotName));
                    UE_LOG(LogTemp, Error, TEXT("에러: %s 위젯의 부모 클래스가 UQuickSlotWidget인지 확인하세요."), *SlotName);
                }
            }
            else
            {
                // 아예 이름으로 위젯을 못 찾았을 때
                GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Red, FString::Printf(TEXT("치명적 에러: 위젯에서 '%s' 이름을 찾을 수 없습니다!"), *SlotName));
                UE_LOG(LogTemp, Fatal, TEXT("치명적 에러: WBP_HUD에서 '%s' 이름의 위젯이 있고 'Is Variable'이 켜져있는지 확인하세요."), *SlotName);
            }
        }

        GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::White, FString::Printf(TEXT("로그: 총 %d개의 슬롯을 배열에 등록함"), QuickSlotArray.Num()));
    }
    else
    {
        GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Red, TEXT("로그: CreateWidget이 실패했습니다!"));
    }

    // --- [호랑이 정렬 로직] ---
    TArray<AActor*> FoundTigers;
    UGameplayStatics::GetAllActorsOfClass(GetWorld(), AMyTiger::StaticClass(), FoundTigers);

    for (AActor* TigerActor : FoundTigers)
    {
        // TigerActor를 AMyTiger 타입으로 변환
        AMyTiger* Tiger = Cast<AMyTiger>(TigerActor);

        // 형변환에 성공했고, Tiger가 유효한지 확인
        if (Tiger)
        {
            // 이제 MyTiger.h의 public에 선언했으므로 에러가 안 날 거야!
            Tiger->FixedXValue = this->FixedXValue;

            FVector TigerLoc = Tiger->GetActorLocation();
            TigerLoc.X = this->FixedXValue;

            // 물리 엔진을 뚫고 강제로 위치를 고정하는 방식
            Tiger->SetActorLocation(TigerLoc, false, nullptr, ETeleportType::TeleportPhysics);
        }
    }
}

void AMyPlayer::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);

    // 축 매핑 (이동)
    PlayerInputComponent->BindAxis("MoveRight", this, &AMyPlayer::MoveRight);

    // 액션 매핑 (상호작용)
    PlayerInputComponent->BindAction("Interact", IE_Pressed, this, &AMyPlayer::Interact);

    // 슬롯 단축키 매핑 (추가된 부분)
    PlayerInputComponent->BindAction("Slot1", IE_Pressed, this, &AMyPlayer::OnSlot1Pressed);
    PlayerInputComponent->BindAction("Slot2", IE_Pressed, this, &AMyPlayer::OnSlot2Pressed);
    PlayerInputComponent->BindAction("Slot3", IE_Pressed, this, &AMyPlayer::OnSlot3Pressed);
    PlayerInputComponent->BindAction("Slot4", IE_Pressed, this, &AMyPlayer::OnSlot4Pressed);
    PlayerInputComponent->BindAction("Slot5", IE_Pressed, this, &AMyPlayer::OnSlot5Pressed);
    PlayerInputComponent->BindAction("Slot6", IE_Pressed, this, &AMyPlayer::OnSlot6Pressed);
    PlayerInputComponent->BindAction("Slot7", IE_Pressed, this, &AMyPlayer::OnSlot7Pressed);
}

void AMyPlayer::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime); // Super를 먼저 호출하는 것이 일반적입니다.

    // 0.0f 대신, 시작할 때 저장한 FixedXValue로 고정!
    FVector CurrentLocation = GetActorLocation();
    CurrentLocation.X = FixedXValue;
    SetActorLocation(CurrentLocation);

    UpdateAnimation();
}

void AMyPlayer::MoveRight(float Value)
{
    // ★ 추가: 스턴 상태이면 조작 불가
    if (bIsStunned) return;

    if ((Controller != nullptr) && (Value != 0.0f) && !bIsHiding && !bIsAttacking)
    {
        AddMovementInput(FVector(0.0f, 1.0f, 0.0f), Value);
        LastDirection = (Value > 0.0f) ? 1 : -1;
    }
}

void AMyPlayer::UpdateAnimation()
{
    UPaperFlipbookComponent* MySprite = GetSprite();

    // 1. 숨어있거나 스프라이트가 없으면 업데이트 안 함
    if (!MySprite || bIsHiding) return;

    // --- [피격 스턴 로직] ---
    if (bIsStunned)
    {
        // 피격 애니메이션(HitFlipbook) 재생 중이면 끝날 때까지 대기
        if (HitFlipbook && MySprite->GetFlipbook() == HitFlipbook)
        {
            if (MySprite->IsPlaying())
            {
                MySprite->SetPlayRate(1.0f); // 피격 동작은 정상 속도로 재생
                return;
            }
        }

        // 피격 애니메이션이 끝났다면 Idle로 바꾸고 멈춤
        if (IdleFlipbook && MySprite->GetFlipbook() != IdleFlipbook)
        {
            MySprite->SetFlipbook(IdleFlipbook);
        }
        MySprite->SetPlayRate(0.0f); // 스턴 중이므로 일시정지
        return;
    }

    // ★ 스턴이 방금 막 풀렸을 때 (PlayRate가 0인 상태) 강제로 깨우는 로직
    if (MySprite->GetPlayRate() == 0.0f && !bIsAttacking)
    {
        MySprite->SetPlayRate(1.0f);
        if (IdleFlipbook) MySprite->SetFlipbook(IdleFlipbook);
        MySprite->Play();
    }
    // ----------------------------

    // 2. 공격 중일 때 처리
    if (bIsAttacking)
    {
        if (AttackFlipbook && MySprite->GetFlipbook() == AttackFlipbook && MySprite->IsPlaying())
        {
            MySprite->SetPlayRate(1.0f);
            return;
        }
        else
        {
            bIsAttacking = false;
        }
    }

    // 3. 이동 속도 처리
    FVector CurrentVelocity = GetVelocity();
    float Speed = CurrentVelocity.Size();

    if (Speed > 10.0f)
    {
        float BaseSpeed = 400.0f;
        float SpeedRatio = Speed / BaseSpeed;
        float FinalPlayRate = FMath::Clamp(SpeedRatio, 0.3f, 2.0f);

        // 이동 시에는 계산된 속도로 재생
        MySprite->SetPlayRate(FinalPlayRate);

        // 방향 설정 (Y축 기준)
        if (CurrentVelocity.Y > 5.0f) // 오른쪽
        {
            if (RunRightFlipbook && MySprite->GetFlipbook() != RunRightFlipbook)
                MySprite->SetFlipbook(RunRightFlipbook);
        }
        else if (CurrentVelocity.Y < -5.0f) // 왼쪽
        {
            if (RunLeftFlipbook && MySprite->GetFlipbook() != RunLeftFlipbook)
                MySprite->SetFlipbook(RunLeftFlipbook);
        }
    }
    else
    {
        // 4. 멈췄을 때 (Idle)
        // ★ 여기서 PlayRate를 살려주고 Play()를 호출해야 멈춘 게 풀려!
        MySprite->SetPlayRate(1.0f);

        if (IdleFlipbook && MySprite->GetFlipbook() != IdleFlipbook)
        {
            MySprite->SetFlipbook(IdleFlipbook);
        }

        if (!MySprite->IsPlaying()) MySprite->Play();
    }
}

void AMyPlayer::Interact()
{
    if (CurrentTargetTree)
    {
        StartChopAction();
        return;
    }

    if (bIsNearRock)
    {
        bIsHiding = !bIsHiding;
        if (UPaperFlipbookComponent* MySprite = GetSprite())
        {
            MySprite->SetHiddenInGame(bIsHiding);
        }
    }
}

void AMyPlayer::StartChopAction()
{
    if (AttackFlipbook && GetSprite())
    {
        bIsAttacking = true;

        // 사운드 재생
        if (ChopSound)
        {
            UAudioComponent* AudioComp = UGameplayStatics::SpawnSound2D(this, ChopSound);
            if (AudioComp)
            {
                AudioComp->bIsUISound = true; // "이건 UI 소리다!" (일시정지 무시)
                AudioComp->Play();
            }
        }

        // ★ [핵심] 미니게임(일시정지) 중에도 이 애니메이션은 계속 돌아가게 설정!
        GetSprite()->SetTickableWhenPaused(true);

        GetSprite()->SetFlipbook(AttackFlipbook);
        GetSprite()->SetLooping(false);
        GetSprite()->PlayFromStart();

        // 0.2초 뒤에 미니게임 위젯 띄우기
        GetWorldTimerManager().SetTimer(MiniGameDelayTimer, this, &AMyPlayer::ShowMinigameWidget, 0.2f, false);

        // 애니메이션이 끝나면 상태를 복구하는 타이머 (일시정지 무시 설정 포함)
        float Duration = AttackFlipbook->GetTotalDuration();
        FTimerDelegate TimerDel;
        TimerDel.BindUObject(this, &AMyPlayer::StopAttackAnimation);

        // 이 타이머도 일시정지 중에도 흘러야 StopAttackAnimation이 호출됩니다.
        GetWorldTimerManager().SetTimer(AttackTimerHandle, TimerDel, Duration, false);
    }
}

void AMyPlayer::ShowMinigameWidget()
{
    // E키 누르자마자 0.2초 뒤 실행되는 부분
    if (CurrentTargetTree)
    {
        CurrentTargetTree->Interact(this); // 여기서 SetPause(true)가 일어납니다.
    }

    // Stop()은 절대 넣지 마세요!
}

void AMyPlayer::PlayAttackAnimation()
{
    if (AttackFlipbook && GetSprite())
    {
        bIsAttacking = true;
        GetSprite()->SetTickableWhenPaused(true);

        // 미니게임 중간에 도끼 휘두를 때 나무 패는 소리 재생
        if (ChopSound)
        {
            UAudioComponent* AudioComp = UGameplayStatics::SpawnSound2D(this, ChopSound);
            if (AudioComp)
            {
                AudioComp->bIsUISound = true; // "이건 UI 소리다!" (일시정지 무시)
                AudioComp->Play();
            }
        }

        GetSprite()->SetFlipbook(AttackFlipbook);
        GetSprite()->SetLooping(false);
        GetSprite()->PlayFromStart();

        // 애니메이션 길이에 맞춰 타이머 설정
        float Duration = AttackFlipbook->GetTotalDuration();
        FTimerDelegate TimerDel;
        TimerDel.BindUObject(this, &AMyPlayer::StopAttackAnimation);

        // ★ 핵심: 일시정지 중에도 이 타이머가 가야 미니게임 종료 시점에 상태가 풀립니다.
        GetWorldTimerManager().SetTimer(AttackTimerHandle, TimerDel, Duration, false);
    }
}

void AMyPlayer::EndStun()
{
    bIsStunned = false;

    if (UPaperFlipbookComponent* MySprite = GetSprite())
    {
        MySprite->SetPlayRate(1.0f);
        MySprite->SetLooping(true);

        if (IdleFlipbook)
            MySprite->SetFlipbook(IdleFlipbook);

        MySprite->Play();
    }
}


void AMyPlayer::StopAttackAnimation()
{
    // 1. 공격 상태 해제 (이게 false가 되어야 다시 걷기 애니메이션이 그려집니다)
    bIsAttacking = false;

    if (GetSprite())
    {
        // 2. 설정 초기화
        GetSprite()->SetTickableWhenPaused(false);
        GetSprite()->SetLooping(true);

        // 3. [가장 중요] 즉시 Idle 상태로 전환하여 '굳은 자세'를 풀어줍니다.
        if (IdleFlipbook)
        {
            GetSprite()->SetFlipbook(IdleFlipbook);
        }

        GetSprite()->Play();
    }
}// MyPlayer.cpp

void AMyPlayer::PlayHitAnimation()
{
    if (HitFlipbook && GetSprite())
    {
        bIsStunned = true; // 이동 불가 상태로 만듦
        bIsAttacking = false; // 공격 중이었다면 취소

        GetSprite()->SetFlipbook(HitFlipbook);
        GetSprite()->SetLooping(false); // 피격 애니메이션은 한 번만 재생
        GetSprite()->PlayFromStart();

        // 애니메이션 길이에 맞춰 스턴 해제 타이머 설정 (기존 EndStun 활용)
        float Duration = HitFlipbook->GetTotalDuration();
        GetWorldTimerManager().SetTimer(AttackTimerHandle, this, &AMyPlayer::EndStun, Duration, false);
    }
}

void AMyPlayer::SelectSlot(int32 SlotIndex)
{
    if (!QuickSlotArray.IsValidIndex(SlotIndex)) return;

    // 1. 이전에 선택했던 슬롯이 있다면 원래 색상(White)으로 복구
    if (QuickSlotArray.IsValidIndex(LastSelectedIndex))
    {
        QuickSlotArray[LastSelectedIndex]->SetSelected(false);
    }

    // 2. 새로 누른 슬롯만 회색으로 변경
    QuickSlotArray[SlotIndex]->SetSelected(true);

    // 3. 현재 인덱스를 '이전 인덱스'로 저장
    LastSelectedIndex = SlotIndex;

    // 로그 출력
    UE_LOG(LogTemp, Warning, TEXT("%d번 슬롯 선택됨!"), SlotIndex + 1);
}

bool AMyPlayer::AddItemToQuickslot(FName ItemID, UTexture2D* ItemIcon, int32 Amount)
{
    if (!ItemIcon) return false;
    if (ItemID.IsNone() || Amount <= 0) return false;

    // 1. 이미 같은 아이콘이 있는 슬롯 찾기 (중첩)
    for (UQuickSlotWidget* Slot : QuickSlotArray)
    {
        // 슬롯의 CurrentIcon(저장된 아이콘)을 비교하는 과정에서 → (Slot && Slot->GetIcon() == ItemIcon)
        // ItemID로 식별하는 조건문으로 변경 → 특급 냉면과 일반 냉면은 다른 아이템이여야 한다.
        if (Slot && Slot->GetCurrentCount() > 0 && Slot->GetCurrentItemID() == ItemID)
        {
            Slot->UpdateSlot(ItemID, ItemIcon, Amount); // 수량 추가
            return true;
        }
    }

    // 2. 같은 아이템이 없으면 빈 슬롯 찾기
    for (UQuickSlotWidget* Slot : QuickSlotArray)
    {
        // 빈 아이콘을 찾는 대신 → (Slot && Slot->GetIcon() == nullptr)
        // 수량이 0인지로 판별
        if (Slot && Slot->GetCurrentCount() <= 0)
        {
            Slot->UpdateSlot(ItemID, ItemIcon, Amount);
            return true; //break;에서 return;으로 변경
        }
    }

    // 슬롯이 모두 꽉 차서 소실된 경우(나중에 대책을 세워야 한다.)
    UE_LOG(LogTemp, Error, TEXT("퀵슬롯 가득 참! [%s] x%d 소실됨"), *ItemID.ToString(), Amount);
    return false;
}

//int32 AMyPlayer::RemoveWoodItem(int32 AmountToRemove)
//{
//    int32 TotalRemoved = 0;
//
//    for (UQuickSlotWidget* Slot : QuickSlotArray)
//    {
//        // 나무 아이콘(WoodIcon)을 가진 슬롯을 찾습니다.
//        if (Slot && Slot->GetIcon() == WoodIcon)
//        {
//            // 현재 슬롯의 수량 확인 (슬롯 위젯에 GetAmount() 같은 함수가 있다고 가정)
//            // 만약 수량 변수가 직접 접근 가능하다면 Slot->CurrentAmount 등을 사용하세요.
//
//            // 여기서는 슬롯 위젯의 UpdateSlot 구조에 맞춰서 뺍니다.
//            // (사용자님의 슬롯 위젯 구현에 따라 수량 차감 로직은 살짝 다를 수 있습니다)
//
//            // 예시: 1개만 뺏는다고 가정할 때
//            Slot->UpdateSlot(WoodIcon, -AmountToRemove);
//            TotalRemoved = AmountToRemove;
//
//            UE_LOG(LogTemp, Warning, TEXT("호랑이가 나무가 %d개 훔쳐갔습니다!"), TotalRemoved);
//            break;
//        }
//    }
//    return TotalRemoved;
//}

int32 AMyPlayer::RemoveWoodItem(int32 AmountToRemove)
{
    int32 TotalRemoved = 0;

    for (UQuickSlotWidget* Slot : QuickSlotArray)
    {
        // 1. 나무 아이콘을 가진 슬롯을 찾는다.
        if (Slot && Slot->GetIcon() == WoodIcon)
        {
            // 2. [핵심] 찾으신 CurrentCount 변수를 이용해 나무가 충분한지 진짜로 검사합니다!
            if (Slot->GetCurrentCount() >= AmountToRemove)
            {
                // 나무가 충분하면 빼기 실행 (-AmountToRemove)
                Slot->UpdateSlot(TEXT("Wood"), WoodIcon, -AmountToRemove);

                // 성공적으로 뺐으므로 반환할 숫자를 기록함
                TotalRemoved = AmountToRemove;

                //UE_LOG(LogTemp, Warning, TEXT("나무 %d개 차감 성공! 현재 남은 나무: %d개"), TotalRemoved, Slot->GetCurrentCount());
                break;
            }
            else
            {
                // 나무가 0개이거나 모자라면 아무것도 안 하고 0 반환 준비
                //UE_LOG(LogTemp, Warning, TEXT("나무가 부족합니다! 현재 보유량: %d개"), Slot->GetCurrentCount());
                break;
            }
        }
    }

    // 3. 차감에 성공했으면 1, 실패했으면(나무가 없으면) 0을 반환
    return TotalRemoved;
}

int32 AMyPlayer::StealWoodItem(int32 AmountToSteal)
{
    // 호랑이 강탈용: 요청량만큼 뺏되, 가진 나무가 모자라면 "있는 만큼만" 뺏는다.
    // 반환값 = 실제로 뺏긴 개수 (나무가 하나도 없으면 0)
    if (AmountToSteal <= 0) return 0;

    for (UQuickSlotWidget* Slot : QuickSlotArray)
    {
        // 나무 아이콘을 가진, 수량이 남아 있는 슬롯을 찾는다
        if (Slot && Slot->GetIcon() == WoodIcon && Slot->GetCurrentCount() > 0)
        {
            const int32 ActuallyStolen = FMath::Min(Slot->GetCurrentCount(), AmountToSteal);
            Slot->UpdateSlot(TEXT("Wood"), WoodIcon, -ActuallyStolen);
            return ActuallyStolen;
        }
    }

    // 나무가 한 개도 없음
    return 0;
}

bool AMyPlayer::RemoveItemFromQuickslot(FName ItemID, int32 AmountToRemove)
{
    // 퀵슬롯 배열 전체적으로 확인
    for (UQuickSlotWidget* Slot : QuickSlotArray)
    {
        // 1. 귀신으로부터 주문받은 아이템과 ID가 일치하는 슬롯을 탐색
        if (Slot && Slot->GetCurrentItemID() == ItemID)
        {
            // 2. 아이템 개수가 충분한지 검사
            if (Slot->GetCurrentCount() >= AmountToRemove)
            {
                // 3. 차감을 실행함 (아이콘은 원래 있던 걸 그대로 쓰면 되고, 개수만 마이너스로 넘기면 됨)
                Slot->UpdateSlot(ItemID, Slot->GetIcon(), -AmountToRemove);

                UE_LOG(LogTemp, Warning, TEXT("[%s] %d개 차감 성공! 남은 개수: %d"), *ItemID.ToString(), AmountToRemove, Slot->GetCurrentCount());
                return true; // 차감 성공
            }
            else
            {
                UE_LOG(LogTemp, Warning, TEXT("아이템이 부족합니다!"));
                return false; // 개수가 부족함
            }
        }
    }

    // 배열을 다 확인했는데 해당 ID를 가진 아이템 자체가 없을 때
    return false;
}

// 물건 구매 함수
bool AMyPlayer::BuyItem(int32 Price) {

    UGhostRestaurantGameInstance* GI = GetGI_Local(this);
    if (!GI)
    {
        UE_LOG(LogTemp, Warning, TEXT("구매 실패: GameInstance 캐스트에 실패했습니다."));
        return false;
    }

    // 돈이 있는지 확인
    if (GI->CurrentMoney >= Price)
    {
        GI->CurrentMoney -= Price;
        UE_LOG(LogTemp, Log, TEXT("구매 성공, 플레이어의 남은 소지금 : %d"), GI->CurrentMoney);
        return true;
    }
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("소지금이 부족합니다, 플레이어의 남은 소지금 : %d / 요구 금액 %d"), GI->CurrentMoney, Price);
        return false;
    }
}

UQuickSlotWidget* AMyPlayer::GetCurrentSelectedSlot() const
{
    // 현재 선택된 인덱스가 유효한지 검사 후 해당 퀵슬롯 위젯 반환
    if (QuickSlotArray.IsValidIndex(LastSelectedIndex))
    {
        return QuickSlotArray[LastSelectedIndex];
    }
    return nullptr;
}

// 플레이어가 서빙하는 음식이 손님의 주문과 맞는가?
// (특급 요리일 경우 ItemID가 다르지만, 원본 주문을 충족시키도록 처리)
bool AMyPlayer::DoesFoodMatchOrder(FName SlotItemID, FName WantedFoodID)
{
    if (SlotItemID.IsNone() || WantedFoodID.IsNone()) return false;

    // 1) 일반 요리로 정확히 일치
    if (SlotItemID == WantedFoodID) return true;

    // 2) 특급 요리는 원본 주문을 충족시킴 (상위 호환)
    const FName SpecialID(*(WantedFoodID.ToString() + TEXT("_special")));
    return SlotItemID == SpecialID;
}

// 물건 판매 함수
void AMyPlayer::SellItem(int32 Price) {
    if (UGhostRestaurantGameInstance* GI = GetGI_Local(this))
    {
        GI->CurrentMoney += Price;
        UE_LOG(LogTemp, Log, TEXT("판매 성공, 플레이어의 남은 소지금 : %d"), GI->CurrentMoney);
    }
}

// 일반 엽전 조회 (HUD/상점/나무 상인 표시용, BlueprintPure)
int32 AMyPlayer::GetCurrentMoney() const
{
    const UGhostRestaurantGameInstance* GI = GetGI_Local(this);
    return GI ? GI->CurrentMoney : 0;
}

// 귀신 서빙 대가 적립 함수 (엔딩 분기 척도용 엽전, 기존 엽전과 분리)
void AMyPlayer::AddEndingCoin(int32 Amount) {
    if (UGhostRestaurantGameInstance* GI = GetGI_Local(this))
    {
        GI->EndingCoin += Amount;
        UE_LOG(LogTemp, Log, TEXT("엔딩 엽전 획득, 현재 엔딩 엽전 : %d"), GI->EndingCoin);
    }
}

// 엔딩 엽전 조회 (HUD 바인딩용, BlueprintPure)
int32 AMyPlayer::GetEndingCoin() const
{
    const UGhostRestaurantGameInstance* GI = GetGI_Local(this);
    return GI ? GI->EndingCoin : 0;
}

bool AMyPlayer::ExecuteSale(ESaleType SaleType, FName ItemID, int32 Amount, UDataTable* PriceTable)
{
    if (!PriceTable)
    {
        UE_LOG(LogTemp, Warning, TEXT("ExecuteSale 실패: PriceTable이 유효하지 않습니다."));
        return false;
    }

    // 1. 가격 조회
    static const FString ContextString(TEXT("ExecuteSale"));
    FItemPriceData* Row = PriceTable->FindRow<FItemPriceData>(ItemID, ContextString);

    if (!Row)
    {
        UE_LOG(LogTemp, Warning, TEXT("ExecuteSale 실패: [%s]에 해당하는 행을 찾을 수 없습니다."), *ItemID.ToString());
        return false;
    }

    // 1-2. 날씨 보정 (기획서 6.1 weather_modifier)
    // 더움/추움일 때만 해당 배율을 적용하고, 정상 날씨는 보정하지 않는다.
    // 판정은 UAPIManager::GetCurrentWeatherState() 한 곳에서만 한다.
    float WeatherMult = 1.0f;
    if (UGameInstance* GameInst = UGameplayStatics::GetGameInstance(this))
    {
        if (const UAPIManager* API = GameInst->GetSubsystem<UAPIManager>())
        {
            switch (API->GetCurrentWeatherState())
            {
            case EWeatherState::Hot:  WeatherMult = Row->HotMultiplier;  break;
            case EWeatherState::Cold: WeatherMult = Row->ColdMultiplier; break;
            default: break; // Normal
            }
        }
    }

    // 데이터 테이블에 배율이 비어 있으면(0) 가격이 0이 되므로 보정 없음으로 처리
    if (WeatherMult <= 0.f)
    {
        WeatherMult = 1.0f;
    }

    int32 TotalPrice = FMath::RoundToInt(Row->BasePrice * Amount * WeatherMult);

    // 2. 재고 차감 (판매 유형에 따라 분기)
    bool bRemoveSuccess = false;

    switch (SaleType)
    {
    case ESaleType::ServeToGhost: // 귀신 상대로 판매하는 경우
    {
        bRemoveSuccess = RemoveItemFromQuickslot(ItemID, Amount);

        if (bRemoveSuccess)
        {
            const bool bIsSpecial = ItemID.ToString().EndsWith(TEXT("_special"));
            const float TipChance = bIsSpecial ? 0.30f : 0.15f;

            if (FMath::FRand() < TipChance)
            {
                TotalPrice += TipAmount * Amount;
                UE_LOG(LogTemp, Log, TEXT("팁 발생! +%d (등급: %s)"),
                    TipAmount * Amount, bIsSpecial ? TEXT("특급") : TEXT("일반"));
            }
        }
        break;
    }
    case ESaleType::SellToMerchant: // 상인 상대로 판매하는 경우
    {
        UE_LOG(LogTemp, Warning, TEXT("ExecuteSale: SellToMerchant는 아직 구현되지 않았습니다."));
        bRemoveSuccess = false;
        break;
    }
    }

    if (!bRemoveSuccess)
    {
        UE_LOG(LogTemp, Warning, TEXT("ExecuteSale 실패: [%s] 재고 차감에 실패했습니다."), *ItemID.ToString());
        return false;
    }

    // 3. 정산
    // 귀신 서빙(ServeToGhost)의 대가는 엔딩 엽전으로, 상인 판매(SellToMerchant)는 기존 엽전으로 적립.
    // 수량 계산 로직(TotalPrice)은 그대로이며, 어느 자원에 쌓이는지만 분기됨.
    switch (SaleType)
    {
    case ESaleType::ServeToGhost:
        AddEndingCoin(TotalPrice);

        // 정산 창(달성한 수익/판매한 음식 수) 집계.
        // EndingCoin과 같은 TotalPrice(기본가 x 날씨 배율 + 팁)를 같은 시점에 더해 두 값이 어긋나지 않게 한다.
        if (UGhostRestaurantGameInstance* GI = GetGI_Local(this))
        {
            GI->Daily_Revenue += TotalPrice;
            GI->Daily_FoodsSold += Amount;
        }
        break;

    case ESaleType::SellToMerchant:
        SellItem(TotalPrice);
        break;
    }

    UE_LOG(LogTemp, Log, TEXT("ExecuteSale 성공: [%s] x%d, 가격 %d (날씨 배율 %.2f)"), *ItemID.ToString(), Amount, TotalPrice, WeatherMult);
    return true;
}