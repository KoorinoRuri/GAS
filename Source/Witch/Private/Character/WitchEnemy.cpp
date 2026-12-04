// Fill out your copyright notice in the Description page of Project Settings.


#include "Character/WitchEnemy.h"

#include "AbilitySystem/WitchAbilitySystemComponent.h"
#include "AbilitySystem/WitchAbilitySystemLibrary.h"
#include "AbilitySystem/WitchAttributeSet.h"
#include "Components/WidgetComponent.h"
#include "UI/Widget/WitchUserWidget.h"
#include "Witch/Witch.h"
#include "WitchGameplayTags.h"
#include "AI/WitchAIController.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

AWitchEnemy::AWitchEnemy()
{
	GetMesh()->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
	AbilitySystemComponent = CreateDefaultSubobject<UWitchAbilitySystemComponent>("AbilitySystemComponent");
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
	
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;
	GetCharacterMovement()->bUseControllerDesiredRotation = true;
	
	AttributeSet  = CreateDefaultSubobject<UWitchAttributeSet>("AttributeSet");
	
	HealthBar = CreateDefaultSubobject<UWidgetComponent>("HealthBar");
	HealthBar->SetupAttachment(GetRootComponent());
}

void AWitchEnemy::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	
	//AI只在服务端起作用？
	if (!HasAuthority()) return;
	WitchAIController = Cast<AWitchAIController>(NewController);
	
	WitchAIController->GetBlackboardComponent()->InitializeBlackboard(*BehaviorTree->BlackboardAsset);
	WitchAIController->RunBehaviorTree(BehaviorTree);
	
	WitchAIController->GetBlackboardComponent()->SetValueAsBool(FName("HitReacting"), false);
	WitchAIController->GetBlackboardComponent()->SetValueAsBool(FName("RangedAttacker"), CharacterClass != ECharacterClass::Warrior);
	
}


void AWitchEnemy::HitReactTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	bHitReacting = NewCount > 0;
	GetCharacterMovement()->MaxWalkSpeed = bHitReacting ? 0.f : BaseWalkSpeed;
	
	WitchAIController->GetBlackboardComponent()->SetValueAsBool(FName("HitReacting"), bHitReacting);
}

void AWitchEnemy::BeginPlay()
{
	Super::BeginPlay();
	GetCharacterMovement()->MaxWalkSpeed = BaseWalkSpeed;
	InitAbilityActorInfo();
	
	if (HasAuthority())
	{
		//只能在服务端调用，因此需要在调用前检查权限
		UWitchAbilitySystemLibrary::GiveStartupAbilities(this, AbilitySystemComponent);
	}
	
	
	//设置小部件控制器
	if (UWitchUserWidget* WitchUserWidget = Cast<UWitchUserWidget>(HealthBar->GetUserWidgetObject()))
	{
		WitchUserWidget->SetWidgetController(this);
	}
	
	//此时能力系统已经初始化完成，可以在这里绑定能力系统的一些委托
	if (const UWitchAttributeSet* WitchAS = CastChecked<UWitchAttributeSet>(AttributeSet))
	{
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(WitchAS->GetHealthAttribute()).AddLambda(
			[this](const FOnAttributeChangeData& Data)
			{
				OnHealthChanged.Broadcast(Data.NewValue);
			}
			);
		
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(WitchAS->GetMaxHealthAttribute()).AddLambda(
			[this](const FOnAttributeChangeData& Data)
			{
				OnMaxHealthChanged.Broadcast(Data.NewValue);
			}
			);
		
		//此处为什么是addUObject？哪里是UObject？
		AbilitySystemComponent->RegisterGameplayTagEvent(FWitchGameplayTags::Get().Effects_HitReact, EGameplayTagEventType::NewOrRemoved).AddUObject(
			this,
			&AWitchEnemy::HitReactTagChanged
			);
		
		//广播初始值
		OnHealthChanged.Broadcast(WitchAS->GetHealth());
		OnMaxHealthChanged.Broadcast(WitchAS->GetMaxHealth());
	}
	
	
}

void AWitchEnemy::InitAbilityActorInfo()
{
	AbilitySystemComponent->InitAbilityActorInfo(this,this);
	Cast<UWitchAbilitySystemComponent>(AbilitySystemComponent)->AbilityActorInfoSet();
	
	if (HasAuthority())
	{
		//需要检查服务端权限
		InitializeDefaultAttributes();
	}
	
}

void AWitchEnemy::InitializeDefaultAttributes() const
{
	UWitchAbilitySystemLibrary::InitializeDefaultAttributes(this, CharacterClass, Level, AbilitySystemComponent);
}

void AWitchEnemy::HighLightActor()
{
	GetMesh()->SetRenderCustomDepth(true);
	GetMesh()->SetCustomDepthStencilValue(CUSTOM_DEPTH_RED);
	Weapon->SetRenderCustomDepth(true);
	Weapon->SetCustomDepthStencilValue(CUSTOM_DEPTH_RED);
}

void AWitchEnemy::UnHighLightActor()
{
	GetMesh()->SetRenderCustomDepth(false);
	Weapon->SetRenderCustomDepth(false);
}

int32 AWitchEnemy::GetPlayerLevel()
{
	return Level;
	
}

void AWitchEnemy::Die()
{
	SetLifeSpan(LifeSpan);
	Super::Die();
	
}
