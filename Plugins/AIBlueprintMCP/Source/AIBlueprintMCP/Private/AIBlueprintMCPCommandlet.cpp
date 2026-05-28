#include "AIBlueprintMCPCommandlet.h"

#include "AIBlueprintMCPBlueprintService.h"
#include "AIBlueprintMCPJson.h"
#include "Dom/JsonObject.h"

UAIBlueprintMCPCommandlet::UAIBlueprintMCPCommandlet()
{
	IsClient = false;
	IsEditor = true;
	IsServer = false;
	LogToConsole = true;
}

int32 UAIBlueprintMCPCommandlet::Main(const FString& Params)
{
	TArray<FString> Tokens;
	TArray<FString> Switches;
	TMap<FString, FString> ParamsMap;
	UCommandlet::ParseCommandLine(*Params, Tokens, Switches, ParamsMap);

	const FString ToolName = ParamsMap.FindRef(TEXT("tool"));
	if (ToolName.IsEmpty())
	{
		UE_LOG(LogTemp, Error, TEXT("Missing required parameter: -tool=<tool_name>"));
		return 1;
	}

	const TSharedPtr<FJsonObject> Args = MakeShared<FJsonObject>();
	for (const TPair<FString, FString>& Pair : ParamsMap)
	{
		if (!Pair.Key.Equals(TEXT("tool"), ESearchCase::IgnoreCase))
		{
			Args->SetStringField(Pair.Key, Pair.Value);
		}
	}

	const FAIBlueprintMCPResult Result = FAIBlueprintMCPBlueprintService::ExecuteTool(ToolName, Args);
	UE_LOG(LogTemp, Display, TEXT("%s"), *FAIBlueprintMCPJson::WriteResult(Result));
	return Result.bSuccess ? 0 : 1;
}
