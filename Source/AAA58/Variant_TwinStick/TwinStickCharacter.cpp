// Copyright Epic Games, Inc. All Rights Reserved.


#include "TwinStickCharacter.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequenceBase.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "TwinStickGameMode.h"
#include "TwinStickAoEAttack.h"
#include "TwinStickProjectile.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogTwinStickAttackAnimation, Log, All);

namespace
{
const FName AttackMontageFallbackRowName(TEXT("Attack"));
constexpr int32 GroundAttackComboStageCount = 5;
constexpr int32 AirAttackComboStageCount = 2;

FVector GetPlanarDirectionOrFallback(const FVector& Direction, const FVector& Fallback)
{
	FVector PlanarDirection(Direction.X, Direction.Y, 0.0f);
	return PlanarDirection.GetSafeNormal(UE_SMALL_NUMBER, Fallback);
}

const FTwinStickAttackMontageConfigRow* GetAttackMontageConfigRow(const FDataTableRowHandle& RowHandle)
{
	if (!RowHandle.DataTable)
	{
		return nullptr;
	}

	static const TCHAR* Context = TEXT("TwinStickAttackMontageConfig");
	if (!RowHandle.RowName.IsNone())
	{
		if (const FTwinStickAttackMontageConfigRow* Row = RowHandle.DataTable->FindRow<FTwinStickAttackMontageConfigRow>(RowHandle.RowName, Context, false))
		{
			return Row;
		}

		UE_LOG(LogTwinStickAttackAnimation, Warning, TEXT("Attack montage config row '%s' was not found in '%s'."),
			*RowHandle.RowName.ToString(),
			*RowHandle.DataTable->GetPathName());
	}

	if (const FTwinStickAttackMontageConfigRow* AttackRow = RowHandle.DataTable->FindRow<FTwinStickAttackMontageConfigRow>(AttackMontageFallbackRowName, Context, false))
	{
		return AttackRow;
	}

	const TArray<FName> RowNames = RowHandle.DataTable->GetRowNames();
	if (RowNames.Num() > 0)
	{
		UE_LOG(LogTwinStickAttackAnimation, Warning, TEXT("Attack montage config is falling back to first row '%s' in '%s'."),
			*RowNames[0].ToString(),
			*RowHandle.DataTable->GetPathName());
		return RowHandle.DataTable->FindRow<FTwinStickAttackMontageConfigRow>(RowNames[0], Context, false);
	}

	UE_LOG(LogTwinStickAttackAnimation, Warning, TEXT("Attack montage config table '%s' has no rows."), *RowHandle.DataTable->GetPathName());
	return nullptr;
}

UAnimSequenceBase* LoadAttackSequence(const TSoftObjectPtr<UAnimSequenceBase>& Sequence)
{
	return Sequence.IsNull() ? nullptr : Sequence.LoadSynchronous();
}

UAnimSequenceBase* LoadGroundAttackSequence(const FTwinStickAttackMontageConfigRow& MontageConfig, int32 GroundAttackComboIndex)
{
	if (MontageConfig.GroundAttackSequences.IsValidIndex(GroundAttackComboIndex))
	{
		return LoadAttackSequence(MontageConfig.GroundAttackSequences[GroundAttackComboIndex]);
	}

	return nullptr;
}

UAnimSequenceBase* LoadAirAttackSequence(const FTwinStickAttackMontageConfigRow& MontageConfig, int32 AirAttackComboIndex)
{
	if (MontageConfig.AirAttackSequences.IsValidIndex(AirAttackComboIndex))
	{
		return LoadAttackSequence(MontageConfig.AirAttackSequences[AirAttackComboIndex]);
	}

	return nullptr;
}
}

ATwinStickCharacter::ATwinStickCharacter()
{
 	PrimaryActorTick.bCanEverTick = true;

	// create the spring arm
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("Spring Arm"));
	SpringArm->SetupAttachment(RootComponent);

	SpringArm->SetRelativeRotation(FRotator(-50.0f, 0.0f, 0.0f));

	SpringArm->TargetArmLength = 2200.0f;
	SpringArm->bDoCollisionTest = false;
	SpringArm->bInheritYaw = false;
	SpringArm->bEnableCameraLag = true;
	SpringArm->CameraLagSpeed = 0.5f;

	// create the camera
	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm);

	Camera->SetFieldOfView(75.0f);

	// configure the character movement
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->GravityScale = 1.5f;
	GetCharacterMovement()->JumpZVelocity = 700.0f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxAcceleration = 1000.0f;
	GetCharacterMovement()->BrakingFrictionFactor = 1.0f;
	GetCharacterMovement()->bCanWalkOffLedges = false;
	GetCharacterMovement()->bOrientRotationToMovement = false;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 640.0f, 0.0f);
	GetCharacterMovement()->bConstrainToPlane = false;
	GetCharacterMovement()->bSnapToPlaneAtStart = false;

	static ConstructorHelpers::FObjectFinder<UInputAction> JumpActionAsset(TEXT("/Game/Variant_TwinStick/Input/Actions/IA_Action_Jump.IA_Action_Jump"));
	if (JumpActionAsset.Succeeded())
	{
		JumpAction = JumpActionAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UInputAction> AttackActionAsset(TEXT("/Game/Variant_TwinStick/Input/Actions/IA_Action_Attack.IA_Action_Attack"));
	if (AttackActionAsset.Succeeded())
	{
		AttackAction = AttackActionAsset.Object;
	}

	static ConstructorHelpers::FObjectFinder<UDataTable> AttackMontageConfigTableAsset(TEXT("/Game/Variant_TwinStick/Data/DT_AttackMontageConfig.DT_AttackMontageConfig"));
	if (AttackMontageConfigTableAsset.Succeeded())
	{
		AttackMontageConfig.DataTable = AttackMontageConfigTableAsset.Object;
		AttackMontageConfig.RowName = AttackMontageFallbackRowName;
	}
}

void ATwinStickCharacter::BeginPlay()
{
	Super::BeginPlay();
	
	GroundMaxWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;

	const FRotator OldRotation = GetActorRotation();
	LastMoveWorldDirection = GetCameraScreenRightDirection();
	AimAngle = LastMoveWorldDirection.Rotation().Yaw;
	SetActorRotation(FRotator(OldRotation.Pitch, AimAngle, OldRotation.Roll));

	// update the items count
	UpdateItems();
}

void ATwinStickCharacter::EndPlay(EEndPlayReason::Type EndPlayReason)
{
	Super::EndPlay(EndPlayReason);

	/** Clear the autofire timer */
	GetWorld()->GetTimerManager().ClearTimer(AutoFireTimer);
}

void ATwinStickCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	// set the player controller reference
	PlayerController = Cast<APlayerController>(GetController());
}

void ATwinStickCharacter::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UpdateJumpMoveSpeedLimit();

	// get the current rotation
	const FRotator OldRotation = GetActorRotation();

	const FRotator TargetRot = FRotator(OldRotation.Pitch, AimAngle, OldRotation.Roll);
	const FRotator NewRotation = FMath::RInterpTo(OldRotation, TargetRot, DeltaTime, AimRotationInterpSpeed);
	SetActorRotation(FRotator(OldRotation.Pitch, NewRotation.Yaw, OldRotation.Roll));
}

void ATwinStickCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// set up the enhanced input action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{

		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATwinStickCharacter::Move);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Completed, this, &ATwinStickCharacter::MoveCompleted);
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Canceled, this, &ATwinStickCharacter::MoveCompleted);
		if (ensureMsgf(JumpAction, TEXT("JumpAction is not assigned on TwinStickCharacter.")))
		{
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ATwinStickCharacter::JumpStarted);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ATwinStickCharacter::JumpCompleted);
			EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Canceled, this, &ATwinStickCharacter::JumpCompleted);
		}
		EnhancedInputComponent->BindAction(StickAimAction, ETriggerEvent::Triggered, this, &ATwinStickCharacter::StickAim);
		EnhancedInputComponent->BindAction(DashAction, ETriggerEvent::Triggered, this, &ATwinStickCharacter::Dash);
		if (ensureMsgf(AttackAction, TEXT("AttackAction is not assigned on TwinStickCharacter.")))
		{
			EnhancedInputComponent->BindAction(AttackAction, ETriggerEvent::Started, this, &ATwinStickCharacter::Attack);
		}
		EnhancedInputComponent->BindAction(AoEAction, ETriggerEvent::Triggered, this, &ATwinStickCharacter::AoEAttack);

	}
}

void ATwinStickCharacter::Move(const FInputActionValue& Value)
{
	// save the input vector
	FVector2D InputVector = Value.Get<FVector2D>();

	// route the input
	DoMove(InputVector.X, InputVector.Y);
}

void ATwinStickCharacter::MoveCompleted(const FInputActionValue& /*Value*/)
{
	CurrentMoveInput = FVector2D::ZeroVector;
}

void ATwinStickCharacter::JumpStarted(const FInputActionValue& /*Value*/)
{
	DoJump();
}

void ATwinStickCharacter::JumpCompleted(const FInputActionValue& /*Value*/)
{
	DoStopJumping();
}

void ATwinStickCharacter::StickAim(const FInputActionValue& Value)
{
	// get the input vector
	FVector2D InputVector = Value.Get<FVector2D>();

	// route the input
	DoAim(InputVector.X, InputVector.Y);
}

void ATwinStickCharacter::MouseAim(const FInputActionValue& /*Value*/)
{
}

void ATwinStickCharacter::Dash(const FInputActionValue& Value)
{
	// route the input
	DoDash();
}

void ATwinStickCharacter::Shoot(const FInputActionValue& Value)
{
	// route the input
	DoShoot();
}

void ATwinStickCharacter::Attack(const FInputActionValue& Value)
{
	// route the input
	DoAttack();
}

void ATwinStickCharacter::AoEAttack(const FInputActionValue& Value)
{
	// route the input
	DoAoEAttack();
}

void ATwinStickCharacter::DoMove(float AxisX, float AxisY)
{
	if (bBlockMovementInputDuringAttack && IsAttackAnimationActive())
	{
		CurrentMoveInput = FVector2D::ZeroVector;
		return;
	}

	// save the input
	CurrentMoveInput.X = FMath::Clamp(AxisX, -1.0f, 1.0f);
	CurrentMoveInput.Y = FMath::Clamp(AxisY, -1.0f, 1.0f);
	const FVector2D WeightedMoveInput(CurrentMoveInput.X * 0.5f, CurrentMoveInput.Y * 1.5f);

	const FVector MoveDirection = GetCameraRelativeMoveDirection(WeightedMoveInput);

	if (!MoveDirection.IsNearlyZero())
	{
		const FVector NormalizedMoveDirection = MoveDirection.GetSafeNormal();
		const float InputScale = FMath::Min(CurrentMoveInput.Size(), 1.0f);

		AddMovementInput(NormalizedMoveDirection, InputScale);

		LastMoveInput = CurrentMoveInput;
		LastMoveWorldDirection = NormalizedMoveDirection;

		// keyboard movement should turn the character toward the input direction
		AimAngle = NormalizedMoveDirection.Rotation().Yaw;
		bUsingMouse = false;
	}
}

void ATwinStickCharacter::DoJump()
{
	Jump();
}

void ATwinStickCharacter::DoStopJumping()
{
	StopJumping();
}

void ATwinStickCharacter::DoAim(float /*AxisX*/, float /*AxisY*/)
{
	bUsingMouse = false;

	// hide the mouse cursor
	if (PlayerController)
	{
		PlayerController->SetShowMouseCursor(false);
	}

	// are we on autofire cooldown?
	if (!bAutoFireActive)
	{
		// set ourselves on cooldown
		bAutoFireActive = true;

		// fire a projectile
		DoShoot();

		// schedule autofire cooldown reset
		GetWorld()->GetTimerManager().SetTimer(AutoFireTimer, this, &ATwinStickCharacter::ResetAutoFire, AutoFireDelay, false);
	}
}

void ATwinStickCharacter::DoDash()
{
	const FVector2D WeightedMoveInput(LastMoveInput.X * 0.5f, LastMoveInput.Y * 1.5f);
	const FVector LaunchDir = GetCameraRelativeMoveDirection(WeightedMoveInput);

	// launch the character in the chosen direction
	if (!LaunchDir.IsNearlyZero())
	{
		LastAnimDashTime = GetWorld()->GetTimeSeconds();
		LaunchCharacter(LaunchDir * DashImpulse, true, false);
	}
}

void ATwinStickCharacter::DoShoot()
{
	// get the actor transform
	FTransform ProjectileTransform = GetActorTransform();

	// apply the projectile spawn offset
	FVector ProjectileLocation = ProjectileTransform.GetLocation() + ProjectileTransform.GetRotation().RotateVector(FVector::ForwardVector * ProjectileOffset);
	ProjectileTransform.SetLocation(ProjectileLocation);

	// ensure we don't spawn a projectile if it collides with a wall or other nearby obstacle
	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::DontSpawnIfColliding;

	ATwinStickProjectile* Projectile = GetWorld()->SpawnActor<ATwinStickProjectile>(ProjectileClass, ProjectileTransform, SpawnParams);
	LastAnimShootTime = GetWorld()->GetTimeSeconds();
}

void ATwinStickCharacter::DoAttack()
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float GameTime = World->GetTimeSeconds();
	if (LastAttackInputTime >= 0.0f && GameTime - LastAttackInputTime <= AttackInputRepeatGuardTime)
	{
		return;
	}

	if (IsAttackAnimationActive())
	{
		const int32 QueueLimit = FMath::Clamp(MaxQueuedAttackInputs, 0, 1);
		if (QueuedAttackInputCount < QueueLimit)
		{
			LastAttackInputTime = GameTime;
			++QueuedAttackInputCount;
		}

		return;
	}

	LastAttackInputTime = GameTime;
	StartAttack(GetCharacterMovement() && GetCharacterMovement()->IsFalling());
}

void ATwinStickCharacter::DoAoEAttack()
{
	// do we have enough items to do an AoE attack?
	if (Items > 0)
	{
		// get the game time
		const float GameTime = GetWorld()->GetTimeSeconds();

		// are we off AoE cooldown?
		if (GameTime - LastAoETime > AoECooldownTime)
		{
			// save the new AoE time
			LastAoETime = GameTime;
			LastAnimAoETime = GameTime;

			// spawn the AoE
			ATwinStickAoEAttack* AoE = GetWorld()->SpawnActor<ATwinStickAoEAttack>(AoEAttackClass, GetActorTransform());

			// decrease the number of items
			--Items;

			// update the items count
			UpdateItems();
		}
	}
}

void ATwinStickCharacter::HandleDamage(float Damage, const FVector& DamageDirection)
{
	// calculate the knockback vector
	FVector LaunchVector = DamageDirection;
	LaunchVector.Z = 0.0f;

	// apply knockback to the character
	LaunchCharacter(LaunchVector * KnockbackStrength, true, true);
	LastAnimHitTime = GetWorld()->GetTimeSeconds();

	// pass control to BP
	BP_Damaged();
}

float ATwinStickCharacter::GetAnimSpeed2D() const
{
	return GetVelocity().Size2D();
}

FVector2D ATwinStickCharacter::GetAnimMoveInput() const
{
	return CurrentMoveInput;
}

float ATwinStickCharacter::GetAnimMoveInputSize() const
{
	return FMath::Min(CurrentMoveInput.Size(), 1.0f);
}

bool ATwinStickCharacter::HasAnimMoveInput() const
{
	return GetAnimMoveInputSize() > AnimMoveInputThreshold;
}

bool ATwinStickCharacter::IsUsingMouseAim() const
{
	return bUsingMouse;
}

float ATwinStickCharacter::GetAnimAimYaw() const
{
	return AimAngle;
}

float ATwinStickCharacter::GetAnimMoveYaw() const
{
	if (LastMoveWorldDirection.IsNearlyZero())
	{
		return GetActorRotation().Yaw;
	}

	return LastMoveWorldDirection.Rotation().Yaw;
}

float ATwinStickCharacter::GetAnimYawDeltaToAim() const
{
	return FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, GetAnimAimYaw());
}

float ATwinStickCharacter::GetAnimYawDeltaToMove() const
{
	return FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, GetAnimMoveYaw());
}

bool ATwinStickCharacter::ShouldAnimTurnInPlace() const
{
	return !HasAnimMoveInput()
		&& GetAnimSpeed2D() <= AnimMoveSpeedThreshold
		&& FMath::Abs(GetAnimYawDeltaToAim()) >= AnimTurnInPlaceYawThreshold;
}

ETwinStickAnimTurnDirection ATwinStickCharacter::GetAnimTurnInPlaceDirection() const
{
	if (!ShouldAnimTurnInPlace())
	{
		return ETwinStickAnimTurnDirection::None;
	}

	return GetAnimYawDeltaToAim() >= 0.0f ? ETwinStickAnimTurnDirection::Right : ETwinStickAnimTurnDirection::Left;
}

bool ATwinStickCharacter::IsAnimDashing() const
{
	return WasAnimEventRecent(LastAnimDashTime);
}

bool ATwinStickCharacter::WasAnimShootingRecently() const
{
	return WasAnimEventRecent(LastAnimShootTime);
}

bool ATwinStickCharacter::WasAnimAttackingRecently() const
{
	return IsAttackAnimationActive() || WasAnimEventRecent(LastAnimAttackTime);
}

bool ATwinStickCharacter::WasAnimGroundAttackingRecently() const
{
	return WasAnimAttackingRecently() && !bLastAttackWasInAir;
}

bool ATwinStickCharacter::WasAnimAirAttackingRecently() const
{
	return WasAnimAttackingRecently() && bLastAttackWasInAir;
}

bool ATwinStickCharacter::WasLastAttackInAir() const
{
	return bLastAttackWasInAir;
}

bool ATwinStickCharacter::WasAnimAoERecently() const
{
	return WasAnimEventRecent(LastAnimAoETime);
}

bool ATwinStickCharacter::WasAnimHitRecently() const
{
	return WasAnimEventRecent(LastAnimHitTime);
}

ETwinStickAnimLocomotionState ATwinStickCharacter::GetAnimLocomotionState() const
{
	if (ShouldAnimTurnInPlace())
	{
		return ETwinStickAnimLocomotionState::Turn;
	}

	const bool bHasMoveInput = HasAnimMoveInput();
	const bool bHasMoveSpeed = GetAnimSpeed2D() > AnimMoveSpeedThreshold;

	if (bHasMoveInput && !bHasMoveSpeed)
	{
		return ETwinStickAnimLocomotionState::Start;
	}

	if (bHasMoveSpeed)
	{
		return bHasMoveInput ? ETwinStickAnimLocomotionState::Move : ETwinStickAnimLocomotionState::Stop;
	}

	return ETwinStickAnimLocomotionState::Idle;
}

ETwinStickAnimOverlayState ATwinStickCharacter::GetAnimOverlayState() const
{
	if (WasAnimHitRecently())
	{
		return ETwinStickAnimOverlayState::Hit;
	}

	if (IsAnimDashing())
	{
		return ETwinStickAnimOverlayState::Dash;
	}

	if (WasAnimAoERecently())
	{
		return ETwinStickAnimOverlayState::AoE;
	}

	if (WasAnimAirAttackingRecently())
	{
		return ETwinStickAnimOverlayState::AirAttack;
	}

	if (WasAnimAttackingRecently())
	{
		return ETwinStickAnimOverlayState::Attack;
	}

	if (WasAnimShootingRecently())
	{
		return ETwinStickAnimOverlayState::Shoot;
	}

	return ETwinStickAnimOverlayState::None;
}

void ATwinStickCharacter::AddPickup()
{
	// increase the item count
	++Items;

	// update the items counter
	UpdateItems();
}

void ATwinStickCharacter::UpdateItems()
{
	// update the game mode
	if (ATwinStickGameMode* GM = Cast<ATwinStickGameMode>(GetWorld()->GetAuthGameMode()))
	{
		GM->ItemUsed(Items);
	}
}

void ATwinStickCharacter::ResetAutoFire()
{
	// reset the autofire flag
	bAutoFireActive = false;
}

bool ATwinStickCharacter::StartAttack(bool bAirAttack)
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const int32 AttackComboIndex = bAirAttack
		? FMath::Clamp(NextAirAttackComboIndex, 0, AirAttackComboStageCount - 1)
		: FMath::Clamp(NextGroundAttackComboIndex, 0, GroundAttackComboStageCount - 1);
	if (!PlayAttackAnimation(bAirAttack, AttackComboIndex))
	{
		if (bAirAttack)
		{
			ResetAirAttackCombo();
		}
		else
		{
			ResetGroundAttackCombo();
		}

		return false;
	}

	if (bBlockMovementInputDuringAttack)
	{
		CurrentMoveInput = FVector2D::ZeroVector;
	}

	ActiveGroundAttackComboIndex = bAirAttack ? INDEX_NONE : AttackComboIndex;
	ActiveAirAttackComboIndex = bAirAttack ? AttackComboIndex : INDEX_NONE;
	bLastAttackWasInAir = bAirAttack;
	LastAnimAttackTime = World->GetTimeSeconds();

	return true;
}

void ATwinStickCharacter::ResetGroundAttackCombo()
{
	NextGroundAttackComboIndex = 0;
}

void ATwinStickCharacter::AdvanceGroundAttackCombo()
{
	const int32 SourceComboIndex = ActiveGroundAttackComboIndex == INDEX_NONE ? NextGroundAttackComboIndex : ActiveGroundAttackComboIndex;
	NextGroundAttackComboIndex = (FMath::Clamp(SourceComboIndex, 0, GroundAttackComboStageCount - 1) + 1) % GroundAttackComboStageCount;
}

void ATwinStickCharacter::ResetAirAttackCombo()
{
	NextAirAttackComboIndex = 0;
}

void ATwinStickCharacter::AdvanceAirAttackCombo()
{
	const int32 SourceComboIndex = ActiveAirAttackComboIndex == INDEX_NONE ? NextAirAttackComboIndex : ActiveAirAttackComboIndex;
	NextAirAttackComboIndex = (FMath::Clamp(SourceComboIndex, 0, AirAttackComboStageCount - 1) + 1) % AirAttackComboStageCount;
}

bool ATwinStickCharacter::IsAttackAnimationActive() const
{
	return bAttackAnimationActive;
}

void ATwinStickCharacter::OnAttackMontageEnded(UAnimMontage* Montage, bool bInterrupted)
{
	if (Montage != ActiveAttackMontage.Get())
	{
		return;
	}

	const bool bEndedGroundAttack = ActiveGroundAttackComboIndex != INDEX_NONE;
	const bool bEndedAirAttack = ActiveAirAttackComboIndex != INDEX_NONE;
	ActiveAttackMontage.Reset();
	bAttackAnimationActive = false;
	ActiveGroundAttackComboIndex = INDEX_NONE;
	ActiveAirAttackComboIndex = INDEX_NONE;

	if (bInterrupted)
	{
		QueuedAttackInputCount = 0;
		ResetGroundAttackCombo();
		ResetAirAttackCombo();
		return;
	}

	if (QueuedAttackInputCount > 0)
	{
		--QueuedAttackInputCount;
		if (bEndedGroundAttack)
		{
			AdvanceGroundAttackCombo();
		}
		else if (bEndedAirAttack)
		{
			AdvanceAirAttackCombo();
		}
		else
		{
			ResetGroundAttackCombo();
			ResetAirAttackCombo();
		}

		if (!StartAttack(bEndedAirAttack))
		{
			QueuedAttackInputCount = 0;
			ResetGroundAttackCombo();
			ResetAirAttackCombo();
		}

		return;
	}

	ResetGroundAttackCombo();
	ResetAirAttackCombo();
}

bool ATwinStickCharacter::PlayAttackAnimation(bool bAirAttack, int32 AttackComboIndex)
{
	const FTwinStickAttackMontageConfigRow* MontageConfig = GetAttackMontageConfigRow(AttackMontageConfig);
	const bool bUseTableConfig = MontageConfig != nullptr;
	UAnimSequenceBase* AttackAnimation = nullptr;
	FName SlotName = AttackSlotName;
	float BlendInTime = AttackBlendInTime;
	float BlendOutTime = AttackBlendOutTime;
	float PlayRate = AttackPlayRate;
	int32 LoopCount = 1;

	if (MontageConfig)
	{
		AttackAnimation = bAirAttack
			? LoadAirAttackSequence(*MontageConfig, FMath::Clamp(AttackComboIndex, 0, AirAttackComboStageCount - 1))
			: LoadGroundAttackSequence(*MontageConfig, FMath::Clamp(AttackComboIndex, 0, GroundAttackComboStageCount - 1));
		SlotName = MontageConfig->SlotName.IsNone() ? AttackSlotName : MontageConfig->SlotName;
		BlendInTime = FMath::Max(0.0f, MontageConfig->BlendInTime);
		BlendOutTime = FMath::Max(0.0f, MontageConfig->BlendOutTime);
		PlayRate = FMath::Max(0.1f, MontageConfig->PlayRate);
		LoopCount = FMath::Max(1, MontageConfig->LoopCount);
	}

	if (!AttackAnimation && !bUseTableConfig)
	{
		AttackAnimation = bAirAttack ? AirAttackAnimation.Get() : GroundAttackAnimation.Get();
	}

	UAnimInstance* AnimInstance = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr;

	if (!AttackAnimation)
	{
		const FString AttackKind = bAirAttack
			? FString::Printf(TEXT("air combo stage %d"), FMath::Clamp(AttackComboIndex, 0, AirAttackComboStageCount - 1) + 1)
			: FString::Printf(TEXT("ground combo stage %d"), FMath::Clamp(AttackComboIndex, 0, GroundAttackComboStageCount - 1) + 1);
		UE_LOG(LogTwinStickAttackAnimation, Warning, TEXT("%s could not play %s attack animation because no sequence is configured. Table='%s', Row='%s'."),
			*GetName(),
			*AttackKind,
			AttackMontageConfig.DataTable ? *AttackMontageConfig.DataTable->GetPathName() : TEXT("None"),
			*AttackMontageConfig.RowName.ToString());
		return false;
	}

	if (!AnimInstance)
	{
		UE_LOG(LogTwinStickAttackAnimation, Warning, TEXT("%s could not play attack animation '%s' because the mesh has no anim instance."),
			*GetName(),
			*AttackAnimation->GetPathName());
		return false;
	}

	UAnimMontage* DynamicMontage = AnimInstance->PlaySlotAnimationAsDynamicMontage(
		AttackAnimation,
		SlotName,
		BlendInTime,
		BlendOutTime,
		PlayRate,
		LoopCount);

	if (!DynamicMontage)
	{
		UE_LOG(LogTwinStickAttackAnimation, Warning, TEXT("%s failed to create dynamic montage from '%s' on slot '%s'."),
			*GetName(),
			*AttackAnimation->GetPathName(),
			*SlotName.ToString());

		return false;
	}

	ActiveAttackMontage = DynamicMontage;
	bAttackAnimationActive = true;

	FOnMontageEnded MontageEndedDelegate;
	MontageEndedDelegate.BindUObject(this, &ATwinStickCharacter::OnAttackMontageEnded);
	AnimInstance->Montage_SetEndDelegate(MontageEndedDelegate, DynamicMontage);

	return true;
}

FVector ATwinStickCharacter::GetCameraScreenRightDirection() const
{
	const FVector SourceDirection = Camera ? Camera->GetRightVector() : FVector::RightVector;
	return GetPlanarDirectionOrFallback(SourceDirection, FVector::RightVector);
}

FVector ATwinStickCharacter::GetCameraScreenUpDirection() const
{
	const FVector SourceDirection = Camera ? Camera->GetUpVector() : FVector::ForwardVector;
	return GetPlanarDirectionOrFallback(SourceDirection, FVector::ForwardVector);
}

FVector ATwinStickCharacter::GetCameraRelativeMoveDirection(const FVector2D& MoveInput) const
{
	// The twin-stick move action stores forward/back on X and right/left on Y.
	const FVector MoveDirection =
		GetCameraScreenUpDirection() * MoveInput.X +
		GetCameraScreenRightDirection() * MoveInput.Y;

	return MoveDirection.GetSafeNormal();
}

bool ATwinStickCharacter::WasAnimEventRecent(float EventTime) const
{
	const UWorld* World = GetWorld();
	if (!World || EventTime < 0.0f)
	{
		return false;
	}

	return World->GetTimeSeconds() - EventTime <= AnimEventHoldTime;
}

void ATwinStickCharacter::UpdateJumpMoveSpeedLimit()
{
	UCharacterMovementComponent* Movement = GetCharacterMovement();
	const bool bInAir = Movement->IsFalling();
	const float AirMaxWalkSpeed = GroundMaxWalkSpeed * JumpMoveSpeedMultiplier;

	Movement->MaxWalkSpeed = bInAir ? AirMaxWalkSpeed : GroundMaxWalkSpeed;

	if (bInAir)
	{
		FVector Velocity = Movement->Velocity;
		const FVector PlanarVelocity(Velocity.X, Velocity.Y, 0.0f);
		const float PlanarSpeed = PlanarVelocity.Size();

		if (PlanarSpeed > AirMaxWalkSpeed)
		{
			const FVector ClampedPlanarVelocity = PlanarVelocity.GetSafeNormal() * AirMaxWalkSpeed;
			Velocity.X = ClampedPlanarVelocity.X;
			Velocity.Y = ClampedPlanarVelocity.Y;
			Movement->Velocity = Velocity;
		}
	}
}

