#pragma once

#include "CoreMinimal.h"

struct FAIBlueprintMCPResult;
class FJsonObject;

class FAIBlueprintMCPJson
{
public:
	static bool ReadJsonObject(const FString& JsonText, TSharedPtr<FJsonObject>& OutObject, FString& OutError);
	static FString WriteJsonObject(const TSharedPtr<FJsonObject>& Object);
	static FString WriteResult(const FAIBlueprintMCPResult& Result);
	static TSharedPtr<FJsonObject> MakeStatusObject();
	static bool ReadString(const TSharedPtr<FJsonObject>& Object, const TCHAR* FieldName, FString& OutValue, FString& OutError, bool bRequired = true);
	static int32 ReadInt(const TSharedPtr<FJsonObject>& Object, const TCHAR* FieldName, int32 DefaultValue);
};
