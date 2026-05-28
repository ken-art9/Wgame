// Copyright Epic Games, Inc. All Rights Reserved.

#include "TwinStickAnimInstance.h"

#include "GameFramework/CharacterMovementComponent.h"

namespace
{
const FName MovementStateMachineName(TEXT("MovementStateMachine"));
}

UTwinStickAnimInstance::UTwinStickAnimInstance(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	RegisterNativeTransitions();
}

void UTwinStickAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	if (!TwinStickCharacter)
	{
		TwinStickCharacter = Cast<ATwinStickCharacter>(TryGetPawnOwner());
	}

	if (!TwinStickCharacter)
	{
		Speed2D = 0.0f;
		bHasMoveInput = false;
		bIsInAir = false;
		bShouldTurnInPlace = false;
		MoveInput = FVector2D::ZeroVector;
		LocomotionState = ETwinStickAnimLocomotionState::Idle;
		TurnDirection = ETwinStickAnimTurnDirection::None;
		OverlayState = ETwinStickAnimOverlayState::None;
		bIsAttacking = false;
		bIsGroundAttacking = false;
		bIsAirAttacking = false;
		return;
	}

	Speed2D = TwinStickCharacter->GetAnimSpeed2D();
	MoveInput = TwinStickCharacter->GetAnimMoveInput();
	bHasMoveInput = TwinStickCharacter->HasAnimMoveInput();
	AimYaw = TwinStickCharacter->GetAnimAimYaw();
	MoveYaw = TwinStickCharacter->GetAnimMoveYaw();
	YawDeltaToAim = TwinStickCharacter->GetAnimYawDeltaToAim();
	YawDeltaToMove = TwinStickCharacter->GetAnimYawDeltaToMove();
	bShouldTurnInPlace = TwinStickCharacter->ShouldAnimTurnInPlace();
	TurnDirection = TwinStickCharacter->GetAnimTurnInPlaceDirection();
	LocomotionState = TwinStickCharacter->GetAnimLocomotionState();
	OverlayState = TwinStickCharacter->GetAnimOverlayState();
	bIsAttacking = TwinStickCharacter->WasAnimAttackingRecently();
	bIsGroundAttacking = TwinStickCharacter->WasAnimGroundAttackingRecently();
	bIsAirAttacking = TwinStickCharacter->WasAnimAirAttackingRecently();

	if (const UCharacterMovementComponent* Movement = TwinStickCharacter->GetCharacterMovement())
	{
		bIsInAir = Movement->IsFalling();
	}
	else
	{
		bIsInAir = false;
	}
}

void UTwinStickAnimInstance::RegisterNativeTransitions()
{
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Idle"), TEXT("Start"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterStart), TEXT("IdleToStart"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Idle"), TEXT("TurnLeft"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterTurnLeft), TEXT("IdleToTurnLeft"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Idle"), TEXT("TurnRight"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterTurnRight), TEXT("IdleToTurnRight"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Idle"), TEXT("JumpStart"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterJumpStart), TEXT("IdleToJumpStart"));

	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Start"), TEXT("Move"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterMove), TEXT("StartToMove"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Start"), TEXT("Idle"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterIdle), TEXT("StartToIdle"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Start"), TEXT("JumpStart"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterJumpStart), TEXT("StartToJumpStart"));

	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Move"), TEXT("Stop"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterStop), TEXT("MoveToStop"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Move"), TEXT("JumpStart"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterJumpStart), TEXT("MoveToJumpStart"));

	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Stop"), TEXT("Idle"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterIdle), TEXT("StopToIdle"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Stop"), TEXT("Start"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterStart), TEXT("StopToStart"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Stop"), TEXT("JumpStart"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterJumpStart), TEXT("StopToJumpStart"));

	AddNativeTransitionBinding(MovementStateMachineName, TEXT("TurnLeft"), TEXT("Idle"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterIdle), TEXT("TurnLeftToIdle"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("TurnLeft"), TEXT("Start"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterStart), TEXT("TurnLeftToStart"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("TurnLeft"), TEXT("JumpStart"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterJumpStart), TEXT("TurnLeftToJumpStart"));

	AddNativeTransitionBinding(MovementStateMachineName, TEXT("TurnRight"), TEXT("Idle"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterIdle), TEXT("TurnRightToIdle"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("TurnRight"), TEXT("Start"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterStart), TEXT("TurnRightToStart"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("TurnRight"), TEXT("JumpStart"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterJumpStart), TEXT("TurnRightToJumpStart"));

	AddNativeTransitionBinding(MovementStateMachineName, TEXT("JumpStart"), TEXT("InAir"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterInAir), TEXT("JumpStartToInAir"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("InAir"), TEXT("Land"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterLand), TEXT("InAirToLand"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Land"), TEXT("Idle"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterIdle), TEXT("LandToIdle"));
	AddNativeTransitionBinding(MovementStateMachineName, TEXT("Land"), TEXT("Start"), FCanTakeTransition::CreateUObject(this, &UTwinStickAnimInstance::CanEnterStart), TEXT("LandToStart"));
}

bool UTwinStickAnimInstance::CanEnterStart() const
{
	return !bIsInAir && bHasMoveInput;
}

bool UTwinStickAnimInstance::CanEnterMove() const
{
	return !bIsInAir && bHasMoveInput && Speed2D >= MoveStateSpeedThreshold;
}

bool UTwinStickAnimInstance::CanEnterStop() const
{
	return !bIsInAir && !bHasMoveInput;
}

bool UTwinStickAnimInstance::CanEnterIdle() const
{
	return !bIsInAir && !bHasMoveInput && !bShouldTurnInPlace && Speed2D <= IdleStateSpeedThreshold;
}

bool UTwinStickAnimInstance::CanEnterTurnLeft() const
{
	return !bIsInAir && !bHasMoveInput && TurnDirection == ETwinStickAnimTurnDirection::Left;
}

bool UTwinStickAnimInstance::CanEnterTurnRight() const
{
	return !bIsInAir && !bHasMoveInput && TurnDirection == ETwinStickAnimTurnDirection::Right;
}

bool UTwinStickAnimInstance::CanEnterJumpStart() const
{
	return bIsInAir;
}

bool UTwinStickAnimInstance::CanEnterInAir() const
{
	return bIsInAir;
}

bool UTwinStickAnimInstance::CanEnterLand() const
{
	return !bIsInAir;
}
