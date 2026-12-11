// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Components/AudioComponent.h"
#include "VoidTriggerEnemy.generated.h"

// 한 적 BP 안에서 랜덤으로 골라 쓸 외형 하나
USTRUCT(BlueprintType)
struct FEnemyVisualVariant
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
    TObjectPtr<class USkeletalMesh> Mesh = nullptr;

    // 비워두면 BP에 설정된 기본 애님 BP를 그대로 사용
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
    TSubclassOf<class UAnimInstance> AnimClass;

    // 지정하면 애님 BP 없이 이 애니메이션 하나를 반복 재생 (걷기/달리기/비행 루프)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
    TObjectPtr<class UAnimationAsset> LoopAnimation = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual", meta = (ClampMin = "0.05"))
    float AnimPlayRate = 1.f;

    // 비워두면 메시 기본 머티리얼 사용. 색 변형용 머티리얼 인스턴스를 슬롯 순서대로 넣음
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
    TArray<TObjectPtr<class UMaterialInterface>> OverrideMaterials;

    // 메시 컴포넌트 상대 위치/회전 (캡슐 바닥 맞추기용)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
    FVector RelativeLocation = FVector(0.f, 0.f, -88.f);

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
    FRotator RelativeRotation = FRotator(0.f, -90.f, 0.f);

    // 스폰마다 이 범위에서 균일 스케일을 랜덤으로 뽑음
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual", meta = (ClampMin = "0.05"))
    float ScaleMin = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual", meta = (ClampMin = "0.05"))
    float ScaleMax = 1.f;

    // 뽑힐 확률 가중치
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual", meta = (ClampMin = "0.0"))
    float Weight = 1.f;
};

UCLASS()
class VOIDTRIGGER_API AVoidTriggerEnemy : public ACharacter
{
    GENERATED_BODY()

public:
    // Sets default values for this character's properties
    AVoidTriggerEnemy();

protected:
    // Called when the game starts or when spawned
    virtual void BeginPlay() override;
    
    virtual void HandleMovement(float DeltaTime);

    // 1. 적에게 부착될 오디오 컴포넌트 (위치 추적용)
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Audio")
    UAudioComponent* AudioComponent;

    // 2. 에디터에서 할당할 사운드 큐 에셋
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Audio")
    USoundBase* EnemySoundCue;

    // 1. 타이머 핸들 선언
    FTimerHandle AudioTimerHandle;

    // 2. 5초마다 실행될 함수
    void PlayPeriodicSound();

    // 재생 간격 (원하시는 대로 조절 가능)
    UPROPERTY(EditAnywhere, Category = "Audio")
    float SoundInterval = 5.0f;
    
    // GameInstance의 방송을 수신할 함수 (반드시 UFUNCTION 매크로가 있어야 합니다)
    UFUNCTION()
    void UpdateOverlayMaterial(bool bEnable);

    // 에디터에서 할당해 줄 아웃라인 머티리얼 원본
    UPROPERTY(EditAnywhere, Category = "Materials")
    class UMaterialInterface* OutlineMaterialData;

    // --- 외형 랜덤 ---
    // 비어 있으면 BP 기본 메시만 사용
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
    TArray<FEnemyVisualVariant> VisualVariants;

    // BP에 원래 설정된 메시도 후보에 포함할지
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual")
    bool bIncludeDefaultMesh = true;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Visual", meta = (ClampMin = "0.0"))
    float DefaultMeshWeight = 1.f;

    // Activate 때마다 호출되어 외형을 다시 뽑음
    void ApplyRandomVisual();

private:
    bool bDefaultVisualCached = false;
    FEnemyVisualVariant DefaultVisual;

public:
    // Called every frame
    virtual void Tick(float DeltaTime) override;

    // Called to bind functionality to input
    virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

    // --- 적 스탯 ---
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float MaxHealth = 50.f;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
    float CurrentHealth;

    // ★ [추가] 풀링 시 체력 무한 증식 방지를 위한 '기본 쌩얼 체력'
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stats")
    float BaseMaxHP = -1.0f;

    // ★ [추가] 웨이브 단계에 맞춰 체력을 뻥튀기하는 함수
    void ApplyWaveScaling(int32 WaveLevel, float HealthIncreaseRate);

    // --- 드랍 아이템 분리 (중요!) ---
    // 1. 기존 경험치 구슬용 클래스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drops")
    TSubclassOf<AActor> ExpOrbClass;
    
    // 2. 새로 만든 특수 아이템(자석, 폭탄, 힐)용 클래스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drops")
    TSubclassOf<class AVoidTriggerDropItem> SpecialItemClass;
    
    // ★ [추가] 골드 아이템 클래스
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drops")
    TSubclassOf<AActor> GoldClass;

    // ★ [추가] 기본 골드 드랍 확률 (0.3 = 30%)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Drops")
    float BaseGoldDropRate = 0.3f;
    
public:
    // 적이 플레이어에게 입힐 데미지
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
    float AttackDamage = 10.f;

    // 공격 쿨타임 (한 번 치고 나서 다시 칠 때까지의 시간)
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
    float AttackDelay = 1.0f;

    // 공격 가능한 상태인지 확인
    bool bCanAttack = true;

    // 공격 쿨타임 초기화 함수
    void ResetAttack();
    
    // --- 데미지 받기 (언리얼 기본 함수 덮어쓰기) ---
    virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, class AController* EventInstigator, AActor* DamageCauser) override;

    // 현재 이 적이 창고에 있는지, 맵에서 활동 중인지 체크하는 변수
    bool bIsActive = true;

    // 죽었을 때: 창고로 들어가는 함수 (Destroy 대체)
    virtual void Deactivate();

    // 창고에서 꺼낼 때: 다시 스폰되는 함수
    virtual void Activate(FVector NewLocation);
    virtual void NotifyActorBeginOverlap(AActor* OtherActor) override;
};