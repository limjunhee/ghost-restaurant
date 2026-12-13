// Fill out your copyright notice in the Description page of Project Settings.


#include "MenuGameMode.h"

AMenuGameMode::AMenuGameMode()
{
    // 1. 메뉴 화면이므로 플레이어가 조종할 캐릭터를 생성하지 않습니다.
    DefaultPawnClass = nullptr;

    // 2. (선택 사항) 메뉴 전용 컨트롤러가 있다면 여기서 지정합니다.
    // PlayerControllerClass = AMenuPlayerController::StaticClass();
}