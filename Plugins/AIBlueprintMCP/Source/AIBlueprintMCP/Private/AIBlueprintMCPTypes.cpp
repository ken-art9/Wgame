#include "AIBlueprintMCPTypes.h"

#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace AIBlueprintMCP
{
namespace
{
bool TryReadStringField(const TSharedPtr<FJsonObject>& InObject, const TArray<FString>& Candidates, FString& OutValue)
{
	for (const FString& Key : Candidates)
	{
		if (InObject->TryGetStringField(Key, OutValue))
		{
			return true;
		}
	}

	return false;
}

bool TryReadBoolField(const TSharedPtr<FJsonObject>& InObject, const TArray<FString>& Candidates, bool& OutValue)
{
	for (const FString& Key : Candidates)
	{
		if (InObject->TryGetBoolField(Key, OutValue))
		{
			return true;
		}
	}

	return false;
}

bool TryReadNumberField(const TSharedPtr<FJsonObject>& InObject, const TArray<FString>& Candidates, double& OutValue)
{
	for (const FString& Key : Candidates)
	{
		if (InObject->TryGetNumberField(Key, OutValue))
		{
			return true;
		}
	}

	return false;
}
} // namespace

EBlueprintCommandType ParseCommandType(const FString& InCommandName)
{
	const FString Normalized = InCommandName.TrimStartAndEnd().ToLower();
	if (Normalized == TEXT("create_actor_blueprint"))
	{
		return EBlueprintCommandType::CreateActorBlueprint;
	}
	if (Normalized == TEXT("add_variable"))
	{
		return EBlueprintCommandType::AddVariable;
	}
	if (Normalized == TEXT("add_function_graph"))
	{
		return EBlueprintCommandType::AddFunctionGraph;
	}
	if (Normalized == TEXT("find_event_graph"))
	{
		return EBlueprintCommandType::FindEventGraph;
	}
	if (Normalized == TEXT("add_print_string_node"))
	{
		return EBlueprintCommandType::AddPrintStringNode;
	}
	if (Normalized == TEXT("connect_exec_pins"))
	{
		return EBlueprintCommandType::ConnectExecPins;
	}
	if (Normalized == TEXT("compile_blueprint"))
	{
		return EBlueprintCommandType::CompileBlueprint;
	}
	if (Normalized == TEXT("save_blueprint"))
	{
		return EBlueprintCommandType::SaveBlueprint;
	}

	return EBlueprintCommandType::Unknown;
}

FString CommandTypeToString(const EBlueprintCommandType Type)
{
	switch (Type)
	{
	case EBlueprintCommandType::CreateActorBlueprint:
		return TEXT("create_actor_blueprint");
	case EBlueprintCommandType::AddVariable:
		return TEXT("add_variable");
	case EBlueprintCommandType::AddFunctionGraph:
		return TEXT("add_function_graph");
	case EBlueprintCommandType::FindEventGraph:
		return TEXT("find_event_graph");
	case EBlueprintCommandType::AddPrintStringNode:
		return TEXT("add_print_string_node");
	case EBlueprintCommandType::ConnectExecPins:
		return TEXT("connect_exec_pins");
	case EBlueprintCommandType::CompileBlueprint:
		return TEXT("compile_blueprint");
	case EBlueprintCommandType::SaveBlueprint:
		return TEXT("save_blueprint");
	default:
		return TEXT("unknown");
	}
}

bool ParseCommandFromJsonObject(const TSharedPtr<FJsonObject>& InObject, FBlueprintCommand& OutCommand, FString& OutError)
{
	if (!InObject.IsValid())
	{
		OutError = TEXT("Command JSON object is invalid.");
		return false;
	}

	OutCommand = FBlueprintCommand();
	OutCommand.Raw = InObject;

	if (!TryReadStringField(InObject, {TEXT("command"), TEXT("op"), TEXT("action")}, OutCommand.CommandName))
	{
		OutError = TEXT("Missing required field: command.");
		return false;
	}
	OutCommand.Type = ParseCommandType(OutCommand.CommandName);
	if (OutCommand.Type == EBlueprintCommandType::Unknown)
	{
		OutError = FString::Printf(TEXT("Unsupported command: %s"), *OutCommand.CommandName);
		return false;
	}

	TryReadStringField(InObject, {TEXT("blueprint"), TEXT("blueprint_path"), TEXT("asset_path")}, OutCommand.BlueprintPath);
	TryReadStringField(InObject, {TEXT("parent_class"), TEXT("parent_class_path")}, OutCommand.ParentClassPath);
	TryReadStringField(InObject, {TEXT("variable_name"), TEXT("name")}, OutCommand.VariableName);
	TryReadStringField(InObject, {TEXT("variable_type"), TEXT("type")}, OutCommand.VariableType);
	TryReadStringField(InObject, {TEXT("variable_subtype"), TEXT("subtype"), TEXT("sub_type")}, OutCommand.VariableSubType);
	TryReadStringField(InObject, {TEXT("default_value"), TEXT("variable_default_value")}, OutCommand.VariableDefaultValue);
	TryReadStringField(InObject, {TEXT("function_name"), TEXT("function")}, OutCommand.FunctionName);
	TryReadStringField(InObject, {TEXT("graph"), TEXT("graph_name")}, OutCommand.GraphName);
	TryReadStringField(InObject, {TEXT("message"), TEXT("text")}, OutCommand.Message);
	TryReadStringField(InObject, {TEXT("node"), TEXT("node_token"), TEXT("node_id")}, OutCommand.NodeToken);
	TryReadStringField(InObject, {TEXT("from_node"), TEXT("from")}, OutCommand.FromNodeToken);
	TryReadStringField(InObject, {TEXT("to_node"), TEXT("to")}, OutCommand.ToNodeToken);
	TryReadStringField(InObject, {TEXT("from_pin"), TEXT("from_pin_name")}, OutCommand.FromPinName);
	TryReadStringField(InObject, {TEXT("to_pin"), TEXT("to_pin_name")}, OutCommand.ToPinName);
	TryReadBoolField(InObject, {TEXT("save_after_compile"), TEXT("save")}, OutCommand.bSaveAfterCompile);
	TryReadBoolField(InObject, {TEXT("expose_on_spawn")}, OutCommand.bExposeOnSpawn);
	TryReadNumberField(InObject, {TEXT("x"), TEXT("node_pos_x"), TEXT("pos_x")}, OutCommand.NodePosX);
	TryReadNumberField(InObject, {TEXT("y"), TEXT("node_pos_y"), TEXT("pos_y")}, OutCommand.NodePosY);

	if (OutCommand.GraphName.IsEmpty())
	{
		OutCommand.GraphName = TEXT("EventGraph");
	}

	switch (OutCommand.Type)
	{
	case EBlueprintCommandType::CreateActorBlueprint:
		if (OutCommand.BlueprintPath.IsEmpty())
		{
			OutError = TEXT("create_actor_blueprint requires blueprint/asset_path.");
			return false;
		}
		if (OutCommand.ParentClassPath.IsEmpty())
		{
			OutCommand.ParentClassPath = TEXT("/Script/Engine.Actor");
		}
		break;
	case EBlueprintCommandType::AddVariable:
		if (OutCommand.BlueprintPath.IsEmpty() || OutCommand.VariableName.IsEmpty() || OutCommand.VariableType.IsEmpty())
		{
			OutError = TEXT("add_variable requires blueprint, variable_name, variable_type.");
			return false;
		}
		break;
	case EBlueprintCommandType::AddFunctionGraph:
		if (OutCommand.BlueprintPath.IsEmpty() || OutCommand.FunctionName.IsEmpty())
		{
			OutError = TEXT("add_function_graph requires blueprint and function_name.");
			return false;
		}
		break;
	case EBlueprintCommandType::FindEventGraph:
	case EBlueprintCommandType::CompileBlueprint:
	case EBlueprintCommandType::SaveBlueprint:
		if (OutCommand.BlueprintPath.IsEmpty())
		{
			OutError = TEXT("This command requires blueprint.");
			return false;
		}
		break;
	case EBlueprintCommandType::AddPrintStringNode:
		if (OutCommand.BlueprintPath.IsEmpty())
		{
			OutError = TEXT("add_print_string_node requires blueprint.");
			return false;
		}
		break;
	case EBlueprintCommandType::ConnectExecPins:
		if (OutCommand.BlueprintPath.IsEmpty() || OutCommand.FromNodeToken.IsEmpty() || OutCommand.ToNodeToken.IsEmpty())
		{
			OutError = TEXT("connect_exec_pins requires blueprint, from_node, to_node.");
			return false;
		}
		break;
	default:
		break;
	}

	return true;
}

bool ParseCommandFromJsonString(const FString& InJson, FBlueprintCommand& OutCommand, FString& OutError)
{
	TSharedPtr<FJsonObject> RootObject;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(InJson);
	if (!FJsonSerializer::Deserialize(Reader, RootObject) || !RootObject.IsValid())
	{
		OutError = TEXT("Invalid command JSON string.");
		return false;
	}

	return ParseCommandFromJsonObject(RootObject, OutCommand, OutError);
}

TSharedPtr<FJsonObject> BuildResultObject(const FBlueprintCommandResult& InResult)
{
	TSharedPtr<FJsonObject> Result = MakeShared<FJsonObject>();
	Result->SetBoolField(TEXT("ok"), InResult.bSuccess);
	Result->SetNumberField(TEXT("error_code"), InResult.ErrorCode);
	Result->SetStringField(TEXT("message"), InResult.Message);
	if (InResult.Data.IsValid())
	{
		Result->SetObjectField(TEXT("data"), InResult.Data);
	}
	return Result;
}

FString BuildResultJson(const FBlueprintCommandResult& InResult)
{
	const TSharedPtr<FJsonObject> Result = BuildResultObject(InResult);
	FString OutJson;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&OutJson);
	FJsonSerializer::Serialize(Result.ToSharedRef(), Writer);
	return OutJson;
}
} // namespace AIBlueprintMCP

