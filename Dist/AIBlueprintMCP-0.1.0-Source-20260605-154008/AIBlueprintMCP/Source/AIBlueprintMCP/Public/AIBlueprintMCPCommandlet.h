#pragma once

#include "CoreMinimal.h"
#include "Commandlets/Commandlet.h"
#include "AIBlueprintMCPCommandlet.generated.h"

UCLASS()
class AIBLUEPRINTMCP_API UAIBlueprintMCPCommandlet : public UCommandlet
{
	GENERATED_BODY()

public:
	UAIBlueprintMCPCommandlet();

	virtual int32 Main(const FString& Params) override;
};
