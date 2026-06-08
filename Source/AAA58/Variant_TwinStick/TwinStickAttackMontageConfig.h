// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "TwinStickAttackMontageConfig.generated.h"

class UAnimSequenceBase;

USTRUCT(BlueprintType)
struct FTwinStickAttackMontageConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	/** Sequence used for the ground attack dynamic montage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage")
	TSoftObjectPtr<UAnimSequenceBase> GroundAttackSequence;

	/** Sequence used for the air attack dynamic montage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage")
	TSoftObjectPtr<UAnimSequenceBase> AirAttackSequence;

	/** Anim slot used for one-shot attack animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage")
	FName SlotName = TEXT("DefaultSlot");

	/** Blend in time for attack slot animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage", meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float BlendInTime = 0.05f;

	/** Blend out time for attack slot animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage", meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float BlendOutTime = 0.15f;

	/** Playback rate for attack slot animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage", meta = (ClampMin = 0.1, ClampMax = 5))
	float PlayRate = 1.0f;

	/** Number of times the generated montage should play. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage", meta = (ClampMin = 1, ClampMax = 10))
	int32 LoopCount = 1;
};
