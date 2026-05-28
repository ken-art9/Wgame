// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "TwinStickCharacter.h"
#include "TwinStickAnimInstance.generated.h"

/**
 * Animation runtime data and native transition rules for the twin-stick player.
 */
UCLASS()
class AAA58_API UTwinStickAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	UTwinStickAnimInstance(const FObjectInitializer& ObjectInitializer);

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	float Speed2D = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	bool bHasMoveInput = false;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	bool bIsInAir = false;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	bool bShouldTurnInPlace = false;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	float AimYaw = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	float MoveYaw = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	float YawDeltaToAim = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	float YawDeltaToMove = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	FVector2D MoveInput = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	ETwinStickAnimLocomotionState LocomotionState = ETwinStickAnimLocomotionState::Idle;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Movement")
	ETwinStickAnimTurnDirection TurnDirection = ETwinStickAnimTurnDirection::None;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Overlay")
	ETwinStickAnimOverlayState OverlayState = ETwinStickAnimOverlayState::None;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Overlay")
	bool bIsAttacking = false;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Overlay")
	bool bIsGroundAttacking = false;

	UPROPERTY(BlueprintReadOnly, Category="Animation|Overlay")
	bool bIsAirAttacking = false;

protected:
	UPROPERTY(Transient)
	TObjectPtr<ATwinStickCharacter> TwinStickCharacter;

	UPROPERTY(EditDefaultsOnly, Category="Animation|Movement")
	float MoveStateSpeedThreshold = 30.0f;

	UPROPERTY(EditDefaultsOnly, Category="Animation|Movement")
	float IdleStateSpeedThreshold = 20.0f;

private:
	void RegisterNativeTransitions();

	bool CanEnterStart() const;
	bool CanEnterMove() const;
	bool CanEnterStop() const;
	bool CanEnterIdle() const;
	bool CanEnterTurnLeft() const;
	bool CanEnterTurnRight() const;
	bool CanEnterJumpStart() const;
	bool CanEnterInAir() const;
	bool CanEnterLand() const;
};
