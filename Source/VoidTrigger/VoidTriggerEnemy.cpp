// Fill out your copyright notice in the Description page of Project Settings.

#include "VoidTriggerEnemy.h"
#include "VoidTriggerCharacter.h"
#include "VoidTriggerDropItem.h"
#include "Kismet/GameplayStatics.h"
#include "VoidTriggerGameInstance.h"
#include "VoidTriggerGameMode.h"
#include "GameFramework/PawnMovementComponent.h" // 추가: 무브먼트 제어를 위해 필요
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequenceBase.h"

// Sets default values
AVoidTriggerEnemy::AVoidTriggerEnemy()
{
    PrimaryActorTick.bCanEverTick = true;
    
    AudioComponent = CreateDefaultSubobject<UAudioComponent>(TEXT("EnemyAudioSource"));
    AudioComponent->SetupAttachment(RootComponent);
    AudioComponent->bAutoActivate = false;
}

// Called when the game starts or when spawned
void AVoidTriggerEnemy::BeginPlay()
{
    Super::BeginPlay();
    
	// GameInstance를 가져와서 우리가 만든 클래스로 형변환
	if (UVoidTriggerGameInstance* GameInst = Cast<UVoidTriggerGameInstance>(GetGameInstance()))
	{
		// 1. 스폰되자마자 현재 설정값으로 초기화 (게임 중간에 스폰되는 적을 위함)
		UpdateOverlayMaterial(GameInst->bCurrentOverlayState);

		// 2. 델리게이트에 내 함수를 연결 (라디오 주파수 맞추기)
		// AddDynamic은 블루프린트 호환(DYNAMIC) 델리게이트에 C++ 함수를 연결할 때 쓰는 매크로입니다.
		GameInst->OnOverlaySettingChanged.AddDynamic(this, &AVoidTriggerEnemy::UpdateOverlayMaterial);
		
		GameInst->RegisterRadarTarget(this);
	}
	
    if (BaseMaxHP < 0.0f)
    {
        BaseMaxHP = MaxHealth;
    }

    // 맵에 처음 배치되었을 때 활성화 상태라면 시작 (보통 스폰 매니저가 제어함)
    if (bIsActive)
    {
        Activate(GetActorLocation());
    }
    else
    {
        // 시작부터 풀링 대기 상태라면 완전히 꺼둠
        Deactivate();
    }
}

// Called every frame
void AVoidTriggerEnemy::Tick(float DeltaTime)
{
    Super::Tick(DeltaTime);

    // 풀링 대기 상태면 절대 이동 연산을 하지 않음
    if (!bIsActive)
    {
       return;
    }

    HandleMovement(DeltaTime);
}

void AVoidTriggerEnemy::HandleMovement(float DeltaTime)
{
    AActor* PlayerActor = UGameplayStatics::GetPlayerPawn(GetWorld(), 0);
    if (!PlayerActor)
    {
       return;
    }

    FVector Direction = (PlayerActor->GetActorLocation() - GetActorLocation()).GetSafeNormal();
    AddMovementInput(Direction);
}

// Called to bind functionality to input
void AVoidTriggerEnemy::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
}

float AVoidTriggerEnemy::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    if (!bIsActive)
    {
       return 0.f;
    }

    Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);

    CurrentHealth -= DamageAmount;

    if (CurrentHealth <= 0.f)
    {
       Deactivate();
    }

    return DamageAmount;
}

void AVoidTriggerEnemy::Deactivate()
{
    if (!bIsActive) return;
    bIsActive = false;
	
    // --- 드롭 로직 유지 ---
    FVector DropLocation = GetActorLocation();
    if (GetWorld())
    {
       FHitResult Hit;
       FVector Start = GetActorLocation();
       FVector End = Start - FVector(0.f, 0.f, 2000.f);
       FCollisionQueryParams QueryParams;
       QueryParams.AddIgnoredActor(this);

       if (GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, QueryParams))
       {
          DropLocation = Hit.Location + FVector(0.f, 0.f, 20.f);
       }
    }

    AVoidTriggerCharacter* Player = Cast<AVoidTriggerCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0));
	
	if (Player)
	{
		Player->NotifyMonsterKill(this);
	}
	AVoidTriggerGameMode* GM = Cast<AVoidTriggerGameMode>(UGameplayStatics::GetGameMode(GetWorld()));
	if (GM)
	{
		GM->AddKillCount();
	}
    float GoldDropBonus = Player ? Player->ResourceDropBonus : 0.0f;
    float SpecialBonus = Player ? Player->SpecialDropBonus : 0.0f;

    float SpecialRoll = FMath::FRand(); 
    if (SpecialRoll <= (0.02f + SpecialBonus)) 
    {
       if (SpecialItemClass && GetWorld())
       {
          AVoidTriggerDropItem* SpawnedItem = GetWorld()->SpawnActor<AVoidTriggerDropItem>(SpecialItemClass, DropLocation, FRotator::ZeroRotator);
          if (SpawnedItem)
          {
             int32 RandomItem = FMath::RandRange(0, 2);
             SpawnedItem->ItemType = static_cast<ESpecialItemType>(RandomItem);
             SpawnedItem->UpdateAppearance();
          }
       }
    }
    
    if (ExpOrbClass)
    {
       GetWorld()->SpawnActor<AActor>(ExpOrbClass, DropLocation, FRotator::ZeroRotator);
    }

    float GoldRoll = FMath::FRand();
    if (GoldRoll <= (BaseGoldDropRate + GoldDropBonus))
    {
       if (GoldClass)
       {
          GetWorld()->SpawnActor<AActor>(GoldClass, DropLocation, FRotator::ZeroRotator);
       }
    }
    
    // --- 최적화: 풀링 대기 상태로 전환 (완전한 비활성화) ---
    SetActorHiddenInGame(true);
    SetActorEnableCollision(false);
    SetActorTickEnabled(false);
    
    // 무브먼트 컴포넌트 강제 중지 (매우 중요)
    if (UPawnMovementComponent* MovementComp = GetMovementComponent())
    {
        MovementComp->Deactivate();
    }
	
	// 2. 타이머 멈추기 (더 이상 소리 재생 시도 안 함)
	GetWorldTimerManager().ClearTimer(AudioTimerHandle);

	// 3. ★ 현재 재생 중인 소리 즉시 멈추기 ★
	if (AudioComponent && AudioComponent->IsPlaying())
	{
		AudioComponent->Stop();
	}
	
	if (UVoidTriggerGameInstance* GameInst = Cast<UVoidTriggerGameInstance>(GetGameInstance()))
	{
		GameInst->UnregisterRadarTarget(this);
	}
}

void AVoidTriggerEnemy::Activate(FVector NewLocation)
{
    bIsActive = true;

    CurrentHealth = MaxHealth;
    SetActorLocation(NewLocation);

    ApplyRandomVisual();
    
    SetActorHiddenInGame(false);
    SetActorEnableCollision(true);
    SetActorTickEnabled(true);
    
    // 무브먼트 컴포넌트 재활성화
    if (UPawnMovementComponent* MovementComp = GetMovementComponent())
    {
        MovementComp->Activate();
    }
	if (UVoidTriggerGameInstance* GameInst = Cast<UVoidTriggerGameInstance>(GetGameInstance()))
	{
		GameInst->RegisterRadarTarget(this);
	}
    // --- 오디오 로직 수정 (재사용 시 타이머 재시작) ---
    GetWorldTimerManager().ClearTimer(AudioTimerHandle); // 혹시 모를 중복 방지
    
    // 1. 활성화 즉시 소리 한 번 재생
    PlayPeriodicSound(); 
    
    // 2. 이후 설정된 간격(SoundInterval)마다 반복 재생
    GetWorldTimerManager().SetTimer(
       AudioTimerHandle, 
       this, 
       &AVoidTriggerEnemy::PlayPeriodicSound, 
       SoundInterval, 
       true 
    );
}

void AVoidTriggerEnemy::ApplyRandomVisual()
{
    USkeletalMeshComponent* MeshComp = GetMesh();
    if (!MeshComp || VisualVariants.Num() == 0) return;

    // 처음 한 번, BP에 설정된 원래 외형을 기억해 둔다
    if (!bDefaultVisualCached)
    {
        bDefaultVisualCached = true;
        DefaultVisual.Mesh = MeshComp->GetSkeletalMeshAsset();
        DefaultVisual.AnimClass = MeshComp->GetAnimClass();
        DefaultVisual.RelativeLocation = MeshComp->GetRelativeLocation();
        DefaultVisual.RelativeRotation = MeshComp->GetRelativeRotation();
        const float S = MeshComp->GetRelativeScale3D().X;
        DefaultVisual.ScaleMin = S;
        DefaultVisual.ScaleMax = S;
        DefaultVisual.Weight = DefaultMeshWeight;
    }

    // 가중치 랜덤 선택
    TArray<const FEnemyVisualVariant*, TInlineAllocator<16>> Candidates;
    float TotalWeight = 0.f;
    if (bIncludeDefaultMesh && DefaultVisual.Mesh && DefaultVisual.Weight > 0.f)
    {
        Candidates.Add(&DefaultVisual);
        TotalWeight += DefaultVisual.Weight;
    }
    for (const FEnemyVisualVariant& V : VisualVariants)
    {
        if (V.Mesh && V.Weight > 0.f)
        {
            Candidates.Add(&V);
            TotalWeight += V.Weight;
        }
    }
    if (Candidates.Num() == 0) return;

    const FEnemyVisualVariant* Picked = Candidates.Last();
    float Roll = FMath::FRandRange(0.f, TotalWeight);
    for (const FEnemyVisualVariant* C : Candidates)
    {
        Roll -= C->Weight;
        if (Roll <= 0.f) { Picked = C; break; }
    }

    // 메시 교체 (같은 메시면 애님 리셋 없이 유지)
    if (MeshComp->GetSkeletalMeshAsset() != Picked->Mesh)
    {
        MeshComp->SetSkeletalMeshAsset(Picked->Mesh);
    }

    if (Picked->LoopAnimation)
    {
        // 애님 BP 없이 루프 애니메이션 하나만 재생. 떼로 몰려와도 동작이 겹치지 않게 시작 지점을 랜덤으로
        MeshComp->PlayAnimation(Picked->LoopAnimation, true);
        MeshComp->SetPlayRate(Picked->AnimPlayRate * FMath::FRandRange(0.9f, 1.1f));
        if (const UAnimSequenceBase* Seq = Cast<UAnimSequenceBase>(Picked->LoopAnimation))
        {
            MeshComp->SetPosition(FMath::FRandRange(0.f, Seq->GetPlayLength()), false);
        }
    }
    else
    {
        TSubclassOf<UAnimInstance> Anim = Picked->AnimClass ? Picked->AnimClass : DefaultVisual.AnimClass;
        const bool bWasSingleNode = MeshComp->GetAnimationMode() != EAnimationMode::AnimationBlueprint;
        if (bWasSingleNode)
        {
            MeshComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
        }
        if (Anim && (bWasSingleNode || MeshComp->GetAnimClass() != Anim))
        {
            MeshComp->SetAnimInstanceClass(Anim);
        }
        MeshComp->SetPlayRate(1.f);
    }

    // 머티리얼: 지정 없으면 메시 기본값으로 되돌림
    MeshComp->EmptyOverrideMaterials();
    for (int32 i = 0; i < Picked->OverrideMaterials.Num(); ++i)
    {
        if (Picked->OverrideMaterials[i])
        {
            MeshComp->SetMaterial(i, Picked->OverrideMaterials[i]);
        }
    }

    const float Scale = FMath::FRandRange(Picked->ScaleMin, FMath::Max(Picked->ScaleMin, Picked->ScaleMax));
    MeshComp->SetRelativeLocationAndRotation(Picked->RelativeLocation, Picked->RelativeRotation);
    MeshComp->SetRelativeScale3D(FVector(Scale));

    // 메시/애님을 바꾸면 포즈가 기본(T포즈)으로 초기화된다.
    // 다음 틱을 기다리지 않고 바로 한 번 평가해 둔다. 레벨업 창 등으로 일시정지된 순간에 스폰돼도 T포즈로 멈춰 보이지 않게.
    MeshComp->TickAnimation(0.f, false);
    MeshComp->RefreshBoneTransforms();
}

void AVoidTriggerEnemy::NotifyActorBeginOverlap(AActor* OtherActor)
{
    Super::NotifyActorBeginOverlap(OtherActor);

    AVoidTriggerCharacter* Player = Cast<AVoidTriggerCharacter>(OtherActor);
    if (Player && bCanAttack)
    {
       UGameplayStatics::ApplyDamage(Player, AttackDamage, GetController(), this, UDamageType::StaticClass());

       bCanAttack = false;
       FTimerHandle AttackTimerHandle;
       GetWorldTimerManager().SetTimer(AttackTimerHandle, this, &AVoidTriggerEnemy::ResetAttack, AttackDelay, false);
    }
}

void AVoidTriggerEnemy::ResetAttack()
{
    bCanAttack = true;
}

void AVoidTriggerEnemy::PlayPeriodicSound()
{
    if (EnemySoundCue && AudioComponent)
    {
       AudioComponent->SetSound(EnemySoundCue);
       AudioComponent->Play();
    }
}

void AVoidTriggerEnemy::ApplyWaveScaling(int32 WaveLevel, float HealthIncreaseRate)
{
    if (BaseMaxHP < 0.0f)
    {
        BaseMaxHP = MaxHealth;
    }

    float Multiplier = 1.0f + ((WaveLevel - 1) * HealthIncreaseRate);
    MaxHealth = BaseMaxHP * Multiplier;
    CurrentHealth = MaxHealth;
}

void AVoidTriggerEnemy::UpdateOverlayMaterial(bool bEnable)
{
	// 캐릭터의 메시 컴포넌트가 유효한지 확인
	if (!GetMesh()) return;

	if (bEnable && OutlineMaterialData)
	{
		// 설정이 켜져있고, 에디터에서 머티리얼을 할당해 두었다면 적용
		GetMesh()->SetOverlayMaterial(OutlineMaterialData);
	}
	else
	{
		// 설정이 꺼졌다면 nullptr을 넣어 오버레이 해제
		GetMesh()->SetOverlayMaterial(nullptr);
	}
}
