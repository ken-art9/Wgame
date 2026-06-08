#include "AIBlueprintMCPJson.h"

#include "AIBlueprintMCPBlueprintService.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "JsonObjectConverter.h"
#include "Misc/App.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

bool FAIBlueprintMCPJson::ReadJsonObject(const FString& JsonText, TSharedPtr<FJsonObject>& OutObject, FString& OutError)
{
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
	if (!FJsonSerializer::Deserialize(Reader, OutObject) || !OutObject.IsValid())
	{
		OutError = TEXT("Request body is not a valid JSON object.");
		return false;
	}

	return true;
}

FString FAIBlueprintMCPJson::WriteJsonObject(const TSharedPtr<FJsonObject>& Object)
{
	FString Output;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Output);
	FJsonSerializer::Serialize(Object.ToSharedRef(), Writer);
	return Output;
}

FString FAIBlueprintMCPJson::WriteResult(const FAIBlueprintMCPResult& Result)
{
	const TSharedPtr<FJsonObject> Response = MakeShared<FJsonObject>();
	Response->SetBoolField(TEXT("success"), Result.bSuccess);
	if (!Result.bSuccess)
	{
		Response->SetStringField(TEXT("error"), Result.Error);
	}
	if (Result.Data.IsValid())
	{
		Response->SetObjectField(TEXT("data"), Result.Data);
	}

	return WriteJsonObject(Response);
}

TSharedPtr<FJsonObject> FAIBlueprintMCPJson::MakeStatusObject()
{
	const TSharedPtr<FJsonObject> Status = MakeShared<FJsonObject>();
	Status->SetStringField(TEXT("service"), TEXT("AIBlueprintMCP"));
	Status->SetStringField(TEXT("version"), TEXT("0.1.0"));
	Status->SetStringField(TEXT("engine"), FApp::GetBuildVersion());
	Status->SetStringField(TEXT("scope"), TEXT("editor-only"));
	Status->SetStringField(TEXT("status_route"), TEXT("/status"));
	Status->SetStringField(TEXT("tool_route"), TEXT("/tool"));

	TArray<TSharedPtr<FJsonValue>> Tools;
	const TArray<FString> ToolNames = {
		TEXT("create_actor_blueprint"),
		TEXT("add_member_variable"),
		TEXT("add_function_graph"),
		TEXT("add_begin_play_print_string"),
		TEXT("compile_blueprint"),
		TEXT("describe_blueprint"),
		TEXT("create_twin_stick_movement_state_machine"),
		TEXT("describe_anim_state_machine"),
		TEXT("execute_blueprint_command"),
		TEXT("find_event_graph"),
		TEXT("add_print_string_node"),
		TEXT("connect_exec_pins"),
		TEXT("save_blueprint")
	};

	for (const FString& ToolName : ToolNames)
	{
		Tools.Add(MakeShared<FJsonValueString>(ToolName));
	}

	Status->SetArrayField(TEXT("tools"), Tools);
	return Status;
}

bool FAIBlueprintMCPJson::ReadString(const TSharedPtr<FJsonObject>& Object, const TCHAR* FieldName, FString& OutValue, FString& OutError, bool bRequired)
{
	if (!Object.IsValid())
	{
		OutError = TEXT("Missing JSON object.");
		return false;
	}

	if (Object->TryGetStringField(FieldName, OutValue))
	{
		return true;
	}

	if (bRequired)
	{
		OutError = FString::Printf(TEXT("Missing required string field '%s'."), FieldName);
		return false;
	}

	OutValue.Reset();
	return true;
}

int32 FAIBlueprintMCPJson::ReadInt(const TSharedPtr<FJsonObject>& Object, const TCHAR* FieldName, int32 DefaultValue)
{
	if (!Object.IsValid())
	{
		return DefaultValue;
	}

	int32 Value = DefaultValue;
	Object->TryGetNumberField(FieldName, Value);
	return Value;
}
