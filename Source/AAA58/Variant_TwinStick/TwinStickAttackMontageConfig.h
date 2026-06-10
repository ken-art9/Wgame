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

	FTwinStickAttackMontageConfigRow()
	{
		GroundAttackSequences.SetNum(5);
		AirAttackSequences.SetNum(2);
	}

	/** Five-stage ground attack combo sequences. Each accepted ground attack input plays one stage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> GroundAttackSequences;

	/** Two-stage air attack combo sequences. Each accepted air attack input plays one stage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage")
	TArray<TSoftObjectPtr<UAnimSequenceBase>> AirAttackSequences;

	/** Anim slot used for one-shot attack animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage")
	FName SlotName = TEXT("DefaultSlot");

	/** Blend in time for attack slot animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage", meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float BlendInTime = 0.6f;

	/** Blend out time for attack slot animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage", meta = (ClampMin = 0, ClampMax = 2, Units = "s"))
	float BlendOutTime = 0.6f;

	/** Playback rate for attack slot animations. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage", meta = (ClampMin = 0.1, ClampMax = 5))
	float PlayRate = 1.0f;

	/** Number of times the generated montage should play. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Attack Montage", meta = (ClampMin = 1, ClampMax = 10))
	int32 LoopCount = 1;
};
