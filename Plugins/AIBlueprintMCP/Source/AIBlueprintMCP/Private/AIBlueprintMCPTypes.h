#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"

namespace AIBlueprintMCP
{
enum class EBlueprintCommandType : uint8
{
	Unknown = 0,
	CreateActorBlueprint,
	AddVariable,
	AddFunctionGraph,
	FindEventGraph,
	AddPrintStringNode,
	ConnectExecPins,
	CompileBlueprint,
	SaveBlueprint
};

struct FBlueprintCommand
{
	EBlueprintCommandType Type = EBlueprintCommandType::Unknown;
	FString CommandName;
	FString BlueprintPath;
	FString ParentClassPath;
	FString VariableName;
	FString VariableType;
	FString VariableSubType;
	FString VariableDefaultValue;
	FString FunctionName;
	FString GraphName;
	FString Message;
	FString NodeToken;
	FString FromNodeToken;
	FString ToNodeToken;
	FString FromPinName;
	FString ToPinName;
	double NodePosX = 0.0;
	double NodePosY = 0.0;
	bool bSaveAfterCompile = false;
	bool bExposeOnSpawn = false;
	TSharedPtr<FJsonObject> Raw;
};

struct FBlueprintCommandResult
{
	bool bSuccess = false;
	int32 ErrorCode = 0;
	FString Message;
	TSharedPtr<FJsonObject> Data;
};

EBlueprintCommandType ParseCommandType(const FString& InCommandName);
FString CommandTypeToString(EBlueprintCommandType Type);

bool ParseCommandFromJsonObject(const TSharedPtr<FJsonObject>& InObject, FBlueprintCommand& OutCommand, FString& OutError);
bool ParseCommandFromJsonString(const FString& InJson, FBlueprintCommand& OutCommand, FString& OutError);

TSharedPtr<FJsonObject> BuildResultObject(const FBlueprintCommandResult& InResult);
FString BuildResultJson(const FBlueprintCommandResult& InResult);
} // namespace AIBlueprintMCP

