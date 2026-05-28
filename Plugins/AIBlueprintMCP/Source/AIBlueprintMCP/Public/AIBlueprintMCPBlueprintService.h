#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

class UBlueprint;
class UEdGraph;

struct FAIBlueprintMCPResult
{
	bool bSuccess = false;
	FString Error;
	TSharedPtr<FJsonObject> Data;

	static FAIBlueprintMCPResult Success();
	static FAIBlueprintMCPResult Success(TSharedPtr<FJsonObject> InData);
	static FAIBlueprintMCPResult Failure(const FString& InError);
};

class FAIBlueprintMCPBlueprintService
{
public:
	static FAIBlueprintMCPResult ExecuteTool(const FString& ToolName, const TSharedPtr<FJsonObject>& Args);

private:
	static FAIBlueprintMCPResult CreateActorBlueprint(const TSharedPtr<FJsonObject>& Args);
	static FAIBlueprintMCPResult AddMemberVariable(const TSharedPtr<FJsonObject>& Args);
	static FAIBlueprintMCPResult AddFunctionGraph(const TSharedPtr<FJsonObject>& Args);
	static FAIBlueprintMCPResult AddBeginPlayPrintString(const TSharedPtr<FJsonObject>& Args);
	static FAIBlueprintMCPResult CompileBlueprint(const TSharedPtr<FJsonObject>& Args);
	static FAIBlueprintMCPResult DescribeBlueprint(const TSharedPtr<FJsonObject>& Args);
	static FAIBlueprintMCPResult CreateTwinStickMovementStateMachine(const TSharedPtr<FJsonObject>& Args);
	static FAIBlueprintMCPResult DescribeAnimStateMachine(const TSharedPtr<FJsonObject>& Args);

	static UBlueprint* LoadBlueprintFromArgs(const TSharedPtr<FJsonObject>& Args, FString& OutError);
	static UEdGraph* FindOrCreateEventGraph(UBlueprint* Blueprint);
	static FString ToObjectPath(const FString& AssetPath);
	static bool IsAllowedAssetPath(const FString& AssetPath, FString& OutError);
	static bool ParseVariablePinType(const FString& TypeName, struct FEdGraphPinType& OutPinType, FString& OutError);
	static bool SaveBlueprint(UBlueprint* Blueprint, FString& OutError);
};
