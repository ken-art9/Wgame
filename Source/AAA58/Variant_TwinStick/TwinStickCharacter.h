// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "TwinStickAttackMontageConfig.h"
#include "TwinStickCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
struct FInputActionValue;
class APlayerController;
class UAnimMontage;
class UAnimSequenceBase;
class UInputAction;
class ATwinStickAoEAttack;
class ATwinStickProjectile;

UENUM(BlueprintType)
enum class ETwinStickAnimLocomotionState : uint8
{
	Idle,
	Start,
	Move,
	Stop,
	Turn
};

UENUM(BlueprintType)
enum class ETwinStickAnimOverlayState : uint8
{
	None,
	Dash,
	Shoot,
	AoE,
	Hit,
	Attack,
	AirAttack
};

UENUM(BlueprintType)
enum class ETwinStickAnimTurnDirection : uint8
{
	None,
	Left,
	Right
};

/**
 *  A player-controlled character for a Twin Stick Shooter game
 *  Automatically rotates to face the movement input direction.
 *  Fires projectiles and spawns AoE attacks.
 */
UCLASS(abstract)
class ATwinStickCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom spring arm */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* SpringArm;

	/** Player Camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* Camera;

protected:

	/** Movement input action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Jump input action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Gamepad aim input action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* StickAimAction;

	/** Legacy mouse aim input action retained for existing Blueprint defaults */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseAimAction;

	/** Dash input action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* DashAction;

	/** Shooting input action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* ShootAction;

	/** Attack input action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* AttackAction;

	/** AoE attack input action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* AoEAction;

	/** Legacy trace channel retained for existing Blueprint defaults */
	UPROPERTY(EditAnywhere, Category="Input")
	TEnumAsByte<ETraceTypeQuery> MouseAimTraceChannel;

	/** Impulse to apply to the character when dashing */
	UPROPERTY(EditAnywhere, Category="Dash", meta = (ClampMin = 0, ClampMax = 10000, Units = "cm/s"))
	float DashImpulse = 2500.0f;

	/** Type of projectile to spawn when shooting */
	UPROPERTY(EditAnywhere, Category="Projectile")
	TSubclassOf<ATwinStickProjectile> ProjectileClass;

	/** Distance ahead of the character that the projectile will be spawned at */
	UPROPERTY(EditAnywhere, Category="Projectile", meta = (ClampMin = 0, ClampMax = 1000, Units = "cm"))
	float ProjectileOffset = 100.0f;

	/** Type of AoE attack actor to spawn */
	UPROPERTY(EditAnywhere, Category="AoE")
	TSubclassOf<ATwinStickAoEAttack> AoEAttackClass;

	/** Data table row used to configure attack dynamic montage sequences. */
	UPROPERTY(EditAnywhere, Category="Attack|Animation", meta = (RowType = "/Script/AAA58.TwinStickAttackMontageConfigRow"))
	FDataTableRowHandle AttackMontageConfig;

	/** Fallback animation to play when attacking on the ground if the table row is not configured. */
	UPROPERTY(EditAnywhere, Category="Attack|Animation|Fallback", AdvancedDisplay)
	TObjectPtr<UAnimSequenceBase> GroundAttackAnimation;

	/** Fallback animation to play when attacking while falling if the table row is not configured. */
	UPROPERTY(EditAnywhere, Category="Attack|Animation|Fallback", AdvancedDisplay)
	TObjectPtr<UAnimSequenceBase> AirAttackAnimation;

	/** Fallback anim slot used if the table row is not configured. */
	UPROPERTY(EditAnywhere, Category="Attack|Animation|Fallback", AdvancedDisplay)
	FName AttackSlotName = TEXT("DefaultSlot");

	/** Fallback blend in time used if the table row is not configured. */
	UPROPERTY(EditAnywhere, Category="Attack|Animation|Fallback", AdvancedDisplay, meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float AttackBlendInTime = 0.6f;

	/** Fallback blend out time used if the table row is not configured. */
	UPROPERTY(EditAnywhere, Category="Attack|Animation|Fallback", AdvancedDisplay, meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float AttackBlendOutTime = 0.6f;

	/** Fallback playback rate used if the table row is not configured. */
	UPROPERTY(EditAnywhere, Category="Attack|Animation|Fallback", AdvancedDisplay, meta = (ClampMin = 0.1, ClampMax = 5))
	float AttackPlayRate = 1.0f;

	/** Minimum time between accepted attack input events. */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (ClampMin = 0, ClampMax = 1, Units = "s"))
	float AttackInputRepeatGuardTime = 0.05f;

	/** Whether one attack input can wait for the current attack animation to finish. */
	UPROPERTY(EditAnywhere, Category="Attack", meta = (ClampMin = 0, ClampMax = 1))
	int32 MaxQueuedAttackInputs = 1;

	/** If true, movement input is ignored until the current attack animation finishes. */
	UPROPERTY(EditAnywhere, Category="Attack")
	bool bBlockMovementInputDuringAttack = true;

	/** Number of starting AoE attack items */
	UPROPERTY(EditAnywhere, Category="AoE")
	int32 Items = 1;

	/** Knockback impulse to apply to the character when they're damaged */
	UPROPERTY(EditAnywhere, Category="Damage", meta = (ClampMin = 0, ClampMax = 1000, Units = "cm"))
	float KnockbackStrength = 2500.0f;

	/** Time to disallow AoE attacks after one is performed */
	UPROPERTY(EditAnywhere, Category="AoE", meta = (ClampMin = 0, ClampMax = 10, Units = "s"))
	float AoECooldownTime = 1.0f;

	/** Speed to blend between our current rotation and the target aim rotation when stick aiming */
	UPROPERTY(EditAnywhere, Category="Aim", meta = (ClampMin = 0, ClampMax = 100, Units = "s"))
	float AimRotationInterpSpeed = 10.0f;

	/** Movement speed multiplier while jumping or falling. */
	UPROPERTY(EditAnywhere, Category="Jump", meta = (ClampMin = 0, ClampMax = 1))
	float JumpMoveSpeedMultiplier = 0.3f;

	/** Game time of the last AoE attack */
	float LastAoETime = 0.0f;

	/** Aim Yaw Angle in degrees */
	float AimAngle = 0.0f;

	/** Pointer to the player controller assigned to this character */
	TObjectPtr<APlayerController> PlayerController;

	/** If true, the player is using mouse aim */
	bool bUsingMouse = false;

	/** Last held move input */
	FVector2D LastMoveInput = FVector2D::ZeroVector;

	/** If true, the player is auto firing while stick aiming */
	bool bAutoFireActive = false;

	/** Ground movement speed used as the jump speed baseline. */
	float GroundMaxWalkSpeed = 600.0f;

	/** Time to wait between autofire attempts */
	UPROPERTY(EditAnywhere, Category="Aim", meta = (ClampMin = 0, ClampMax = 5, Units = "s"))
	float AutoFireDelay = 0.2f;

	/** How long one-shot gameplay events stay visible to animation. */
	UPROPERTY(EditAnywhere, Category="Animation|Runtime", meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float AnimEventHoldTime = 0.25f;

	/** Minimum planar speed that animation treats as movement. */
	UPROPERTY(EditAnywhere, Category="Animation|Runtime", meta = (ClampMin = 0, ClampMax = 1000, Units = "cm/s"))
	float AnimMoveSpeedThreshold = 5.0f;

	/** Minimum input size that animation treats as active input. */
	UPROPERTY(EditAnywhere, Category="Animation|Runtime", meta = (ClampMin = 0, ClampMax = 1))
	float AnimMoveInputThreshold = 0.1f;

	/** Yaw delta required before animation treats idle rotation as turn-in-place. */
	UPROPERTY(EditAnywhere, Category="Animation|Runtime", meta = (ClampMin = 0, ClampMax = 180, Units = "deg"))
	float AnimTurnInPlaceYawThreshold = 45.0f;

	/** Timer to handle stick autofire */
	FTimerHandle AutoFireTimer;

	/** Current frame move input, cleared when the move action is released. */
	FVector2D CurrentMoveInput = FVector2D::ZeroVector;

	/** Last valid world-space movement direction. */
	FVector LastMoveWorldDirection = FVector::ForwardVector;

	/** Last time an animation-visible dash happened. */
	float LastAnimDashTime = -1.0f;

	/** Last time an animation-visible shot happened. */
	float LastAnimShootTime = -1.0f;

	/** Last time an animation-visible attack happened. */
	float LastAnimAttackTime = -1.0f;

	/** Last time attack input was accepted. */
	float LastAttackInputTime = -1.0f;

	/** Number of accepted attack inputs waiting behind the active attack animation. */
	int32 QueuedAttackInputCount = 0;

	/** Ground combo stage that will play when the next ground attack starts. */
	int32 NextGroundAttackComboIndex = 0;

	/** Ground combo stage currently playing, or INDEX_NONE for air attacks. */
	int32 ActiveGroundAttackComboIndex = INDEX_NONE;

	/** Air combo stage that will play when the next air attack starts. */
	int32 NextAirAttackComboIndex = 0;

	/** Air combo stage currently playing, or INDEX_NONE for ground attacks. */
	int32 ActiveAirAttackComboIndex = INDEX_NONE;

	/** The attack montage currently owning the attack slot. */
	TWeakObjectPtr<UAnimMontage> ActiveAttackMontage;

	/** True until the active attack montage reaches its end callback. */
	bool bAttackAnimationActive = false;

	/** True if the most recent attack started while the character was falling. */
	bool bLastAttackWasInAir = false;

	/** Last time an animation-visible AoE happened. */
	float LastAnimAoETime = -1.0f;

	/** Last time an animation-visible hit reaction happened. */
	float LastAnimHitTime = -1.0f;

public:
	
	/** Constructor */
	ATwinStickCharacter();

protected:

	/** Gameplay Initialization */
	virtual void BeginPlay() override;

	/** Gameplay cleanup */
	virtual void EndPlay(EEndPlayReason::Type EndPlayReason) override;

	/** Possessed by controller initialization */
	virtual void NotifyControllerChanged() override;

public:	
	
	/** Updates the character's rotation to face the current movement direction */
	virtual void Tick(float DeltaTime) override;

	/** Adds input bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Handles movement inputs */
	void Move(const FInputActionValue& Value);

	/** Handles movement input release */
	void MoveCompleted(const FInputActionValue& Value);

	/** Handles jump press */
	void JumpStarted(const FInputActionValue& Value);

	/** Handles jump release */
	void JumpCompleted(const FInputActionValue& Value);

	/** Handles joypad aim */
	void StickAim(const FInputActionValue& Value);

	/** Handles mouse aim */
	void MouseAim(const FInputActionValue& Value);

	/** Performs a dash */
	void Dash(const FInputActionValue& Value);

	/** Shoots projectiles */
	void Shoot(const FInputActionValue& Value);

	/** Performs a basic attack */
	void Attack(const FInputActionValue& Value);

	/** Performs an AoE Attack */
	void AoEAttack(const FInputActionValue& Value);

public:

	/** Handles move inputs from both input actions and touch interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoMove(float AxisX, float AxisY);

	/** Handles jump input from input actions and touch interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoJump();

	/** Handles jump release from input actions and touch interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoStopJumping();

	/** Handles aim inputs from both input actions and touch interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoAim(float AxisX, float AxisY);

	/** Handles dash inputs from both input actions and touch interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoDash();

	/** Handles shoot inputs from both input actions and touch interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoShoot();

	/** Handles attack inputs from both input actions and touch interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoAttack();

	/** Handles aoe attack inputs from both input actions and touch interface */
	UFUNCTION(BlueprintCallable, Category="Input")
	void DoAoEAttack();

	/** Current planar movement speed, for animation blueprints. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	float GetAnimSpeed2D() const;

	/** Current move input vector, for animation blueprints. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	FVector2D GetAnimMoveInput() const;

	/** Current move input magnitude, for animation blueprints. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	float GetAnimMoveInputSize() const;

	/** True while movement input is actively held. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool HasAnimMoveInput() const;

	/** True when the character is currently using mouse aim. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool IsUsingMouseAim() const;

	/** World-space aim yaw in degrees. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	float GetAnimAimYaw() const;

	/** World-space movement yaw in degrees. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	float GetAnimMoveYaw() const;

	/** Signed yaw delta from actor facing to aim yaw. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	float GetAnimYawDeltaToAim() const;

	/** Signed yaw delta from actor facing to move yaw. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	float GetAnimYawDeltaToMove() const;

	/** True when idle animation should play a turn-in-place response. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool ShouldAnimTurnInPlace() const;

	/** Direction for idle turn-in-place animation. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	ETwinStickAnimTurnDirection GetAnimTurnInPlaceDirection() const;

	/** True shortly after dash begins. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool IsAnimDashing() const;

	/** True shortly after the character shoots. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool WasAnimShootingRecently() const;

	/** True shortly after the character performs a basic attack. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool WasAnimAttackingRecently() const;

	/** True shortly after a ground attack starts. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool WasAnimGroundAttackingRecently() const;

	/** True shortly after an air attack starts. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool WasAnimAirAttackingRecently() const;

	/** True if the most recent attack started while the character was falling. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool WasLastAttackInAir() const;

	/** True shortly after an AoE attack begins. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool WasAnimAoERecently() const;

	/** True shortly after the character is damaged. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	bool WasAnimHitRecently() const;

	/** Coarse locomotion state for animation blueprints. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	ETwinStickAnimLocomotionState GetAnimLocomotionState() const;

	/** Coarse overlay/action state for animation blueprints. */
	UFUNCTION(BlueprintPure, Category="Animation|Runtime")
	ETwinStickAnimOverlayState GetAnimOverlayState() const;

public:

	/** Applies collision impact to the player */
	void HandleDamage(float Damage, const FVector& DamageDirection);

protected:

	/** Allows Blueprint code to react to damage */
	UFUNCTION(BlueprintImplementableEvent, Category="Damage", meta = (DisplayName = "Damaged"))
	void BP_Damaged();

public:

	/** Gives the player a pickup item */
	void AddPickup();

protected:

	/** Updates the items counter on the Game Mode */
	void UpdateItems();

	/** Resets stick the aim autofire flag after the autofire timer has expired */
	void ResetAutoFire();

	/** Starts an attack immediately if an animation can be played. */
	bool StartAttack(bool bAirAttack);

	/** Resets the ground combo so the next idle attack starts at stage one. */
	void ResetGroundAttackCombo();

	/** Advances the ground combo to the stage after the active stage. */
	void AdvanceGroundAttackCombo();

	/** Resets the air combo so the next idle air attack starts at stage one. */
	void ResetAirAttackCombo();

	/** Advances the air combo to the stage after the active stage. */
	void AdvanceAirAttackCombo();

	/** True while an attack animation is active or blending out. */
	bool IsAttackAnimationActive() const;

	/** Handles the active attack montage finishing. */
	void OnAttackMontageEnded(UAnimMontage* Montage, bool bInterrupted);

	/** Plays the selected one-shot attack animation. */
	bool PlayAttackAnimation(bool bAirAttack, int32 AttackComboIndex);

	/** Ground-space direction for the right side of the current camera view. */
	FVector GetCameraScreenRightDirection() const;

	/** Ground-space direction for the top side of the current camera view. */
	FVector GetCameraScreenUpDirection() const;

	/** Converts 2D movement input into a camera-aligned ground-space direction. */
	FVector GetCameraRelativeMoveDirection(const FVector2D& MoveInput) const;

	/** Returns true while an animation event is within the hold window. */
	bool WasAnimEventRecent(float EventTime) const;

	/** Applies the lower air movement cap while jumping. */
	void UpdateJumpMoveSpeedLimit();
};
