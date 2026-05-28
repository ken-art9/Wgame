#include "AIBlueprintMCPBlueprintService.h"

#include "AIBlueprintMCPTypes.h"
#include "Animation/AnimBlueprint.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimationAsset.h"
#include "AnimationBlueprintLibrary.h"
#include "AnimationGraph.h"
#include "AnimationStateGraph.h"
#include "AnimationStateMachineGraph.h"
#include "AnimationTransitionGraph.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SequencePlayer.h"
#include "AnimGraphNode_StateMachine.h"
#include "AnimGraphNode_StateResult.h"
#include "AnimStateEntryNode.h"
#include "AnimStateNode.h"
#include "AnimStateTransitionNode.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphNode.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "Engine/Blueprint.h"
#include "Engine/BlueprintGeneratedClass.h"
#include "GameFramework/Actor.h"
#include "K2Node_CallFunction.h"
#include "K2Node_Event.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Kismet2/Kismet2NameValidators.h"
#include "Misc/PackageName.h"
#include "ScopedTransaction.h"
#include "UObject/Package.h"
#include "UObject/NoExportTypes.h"
#include "UObject/SavePackage.h"

namespace
{
FString ReadStringArg(const TSharedPtr<FJsonObject>& Args, const TArray<FString>& Candidates, const FString& DefaultValue = FString())
{
	if (!Args.IsValid())
	{
		return DefaultValue;
	}

	FString Value;
	for (const FString& Key : Candidates)
	{
		if (Args->TryGetStringField(Key, Value))
		{
			return Value;
		}
	}

	return DefaultValue;
}

double ReadNumberArg(const TSharedPtr<FJsonObject>& Args, const TArray<FString>& Candidates, const double DefaultValue = 0.0)
{
	if (!Args.IsValid())
	{
		return DefaultValue;
	}

	double Value = 0.0;
	for (const FString& Key : Candidates)
	{
		if (Args->TryGetNumberField(Key, Value))
		{
			return Value;
		}
	}

	return DefaultValue;
}

bool ReadBoolArg(const TSharedPtr<FJsonObject>& Args, const TArray<FString>& Candidates, const bool DefaultValue = false)
{
	if (!Args.IsValid())
	{
		return DefaultValue;
	}

	bool Value = false;
	for (const FString& Key : Candidates)
	{
		if (Args->TryGetBoolField(Key, Value))
		{
			return Value;
		}
	}

	return DefaultValue;
}

bool TryResolveClass(const FString& ClassPath, UClass*& OutClass)
{
	OutClass = nullptr;
	if (ClassPath.IsEmpty())
	{
		return false;
	}

	OutClass = FindObject<UClass>(nullptr, *ClassPath);
	if (!OutClass)
	{
		OutClass = LoadObject<UClass>(nullptr, *ClassPath);
	}
	return OutClass != nullptr;
}

UEdGraph* FindGraphByName(UBlueprint* Blueprint, const FString& GraphName)
{
	if (!Blueprint)
	{
		return nullptr;
	}

	const FName TargetName(*GraphName);

	for (UEdGraph* Graph : Blueprint->UbergraphPages)
	{
		if (Graph && Graph->GetFName() == TargetName)
		{
			return Graph;
		}
	}

	for (UEdGraph* Graph : Blueprint->FunctionGraphs)
	{
		if (Graph && Graph->GetFName() == TargetName)
		{
			return Graph;
		}
	}

	for (UEdGraph* Graph : Blueprint->MacroGraphs)
	{
		if (Graph && Graph->GetFName() == TargetName)
		{
			return Graph;
		}
	}

	return nullptr;
}

UEdGraphNode* FindNodeByToken(UEdGraph* Graph, const FString& Token)
{
	if (!Graph || Token.IsEmpty())
	{
		return nullptr;
	}

	FGuid ParsedGuid;
	const bool bIsGuid = FGuid::Parse(Token, ParsedGuid);

	for (UEdGraphNode* Node : Graph->Nodes)
	{
		if (!Node)
		{
			continue;
		}

		if (bIsGuid && Node->NodeGuid == ParsedGuid)
		{
			return Node;
		}

		if (Node->GetName().Equals(Token, ESearchCase::IgnoreCase))
		{
			return Node;
		}

		const FString Title = Node->GetNodeTitle(ENodeTitleType::ListView).ToString();
		if (Title.Equals(Token, ESearchCase::IgnoreCase))
		{
			return Node;
		}

		if (const UK2Node_Event* EventNode = Cast<UK2Node_Event>(Node))
		{
			if (EventNode->GetFunctionName().ToString().Equals(Token, ESearchCase::IgnoreCase))
			{
				return Node;
			}
		}
	}

	return nullptr;
}

bool ValidateKismetName(const UBlueprint* Blueprint, const FString& Name, FString& OutError)
{
	if (!Blueprint)
	{
		OutError = TEXT("Blueprint is null.");
		return false;
	}

	FKismetNameValidator Validator(Blueprint);
	const EValidatorResult Result = Validator.IsValid(Name);
	if (Result != EValidatorResult::Ok)
	{
		OutError = INameValidatorInterface::GetErrorString(Name, Result);
		return false;
	}

	return true;
}

UEdGraphPin* FindExecPin(UEdGraphNode* Node, const FString& PinName, const EEdGraphPinDirection Direction)
{
	if (!Node)
	{
		return nullptr;
	}

	if (!PinName.IsEmpty())
	{
		UEdGraphPin* Named = Node->FindPin(FName(*PinName));
		if (Named && Named->Direction == Direction && Named->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
		{
			return Named;
		}
	}

	for (UEdGraphPin* Pin : Node->Pins)
	{
		if (Pin && Pin->Direction == Direction && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Exec)
		{
			return Pin;
		}
	}

	return nullptr;
}

FAIBlueprintMCPResult BuildGraphResult(const UEdGraph* Graph)
{
	const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("graph"), Graph ? Graph->GetName() : TEXT(""));
	return FAIBlueprintMCPResult::Success(Data);
}

FString ToAssetObjectPath(const FString& AssetPath)
{
	FString Path = AssetPath.TrimStartAndEnd();
	if (Path.IsEmpty() || Path.Contains(TEXT(".")))
	{
		return Path;
	}

	if (!FPackageName::IsValidLongPackageName(Path))
	{
		return Path;
	}

	const FString AssetName = FPackageName::GetLongPackageAssetName(Path);
	return FString::Printf(TEXT("%s.%s"), *Path, *AssetName);
}

UEdGraphPin* FindFirstPinByDirection(UEdGraphNode* Node, const EEdGraphPinDirection Direction)
{
	if (!Node)
	{
		return nullptr;
	}

	for (UEdGraphPin* Pin : Node->Pins)
	{
		if (Pin && Pin->Direction == Direction)
		{
			return Pin;
		}
	}

	return nullptr;
}

template<typename NodeType>
NodeType* AddAnimEditorNode(UEdGraph* Graph, const int32 NodePosX, const int32 NodePosY)
{
	if (!Graph)
	{
		return nullptr;
	}

	NodeType* Node = NewObject<NodeType>(Graph, NodeType::StaticClass(), NAME_None, RF_Transactional);
	if (!Node)
	{
		return nullptr;
	}

	Node->CreateNewGuid();
	Node->NodePosX = NodePosX;
	Node->NodePosY = NodePosY;
	Graph->AddNode(Node, true, false);
	Node->PostPlacedNewNode();
	Node->AllocateDefaultPins();
	return Node;
}

bool ConnectPins(UEdGraph* Graph, UEdGraphPin* OutputPin, UEdGraphPin* InputPin, FString& OutError, const bool bBreakExistingInput = true)
{
	if (!Graph || !OutputPin || !InputPin)
	{
		OutError = TEXT("Cannot connect graph pins: graph or pin is null.");
		return false;
	}

	const UEdGraphSchema* Schema = Graph->GetSchema();
	if (!Schema)
	{
		OutError = TEXT("Cannot connect graph pins: graph schema is null.");
		return false;
	}

	if (bBreakExistingInput)
	{
		InputPin->BreakAllPinLinks();
	}

	if (!Schema->TryCreateConnection(OutputPin, InputPin))
	{
		OutError = TEXT("Graph schema refused pin connection.");
		return false;
	}

	return true;
}

UAnimGraphNode_Root* FindAnimRootNode(UAnimationGraph* AnimGraph)
{
	if (!AnimGraph)
	{
		return nullptr;
	}

	for (UEdGraphNode* Node : AnimGraph->Nodes)
	{
		if (UAnimGraphNode_Root* RootNode = Cast<UAnimGraphNode_Root>(Node))
		{
			return RootNode;
		}
	}

	return nullptr;
}

UAnimGraphNode_StateMachine* FindStateMachineNode(UAnimationGraph* AnimGraph, const FString& MachineName)
{
	if (!AnimGraph)
	{
		return nullptr;
	}

	for (UEdGraphNode* Node : AnimGraph->Nodes)
	{
		UAnimGraphNode_StateMachine* StateMachineNode = Cast<UAnimGraphNode_StateMachine>(Node);
		if (!StateMachineNode)
		{
			continue;
		}

		const FString GraphName = StateMachineNode->EditorStateMachineGraph ? StateMachineNode->EditorStateMachineGraph->GetName() : FString();
		if (GraphName.Equals(MachineName, ESearchCase::IgnoreCase) || StateMachineNode->GetStateMachineName().Equals(MachineName, ESearchCase::IgnoreCase))
		{
			return StateMachineNode;
		}
	}

	return nullptr;
}

UAnimStateEntryNode* FindStateEntryNode(UAnimationStateMachineGraph* StateMachineGraph)
{
	if (!StateMachineGraph)
	{
		return nullptr;
	}

	for (UEdGraphNode* Node : StateMachineGraph->Nodes)
	{
		if (UAnimStateEntryNode* EntryNode = Cast<UAnimStateEntryNode>(Node))
		{
			return EntryNode;
		}
	}

	return nullptr;
}

UAnimationAsset* LoadAnimationForState(const FString& AssetPath, FString& OutError)
{
	const FString ObjectPath = ToAssetObjectPath(AssetPath);
	if (ObjectPath.IsEmpty())
	{
		OutError = TEXT("Animation asset path is empty.");
		return nullptr;
	}

	UAnimationAsset* AnimationAsset = LoadObject<UAnimationAsset>(nullptr, *ObjectPath);
	if (!AnimationAsset)
	{
		OutError = FString::Printf(TEXT("Could not load animation asset: %s"), *ObjectPath);
		return nullptr;
	}

	return AnimationAsset;
}

bool FillStateWithSequence(UAnimStateNode* StateNode, const FString& AnimationPath, const bool bLoopAnimation, FString& OutError)
{
	if (!StateNode || !StateNode->BoundGraph)
	{
		OutError = TEXT("State node or bound state graph is null.");
		return false;
	}

	UAnimationStateGraph* StateGraph = Cast<UAnimationStateGraph>(StateNode->BoundGraph);
	if (!StateGraph)
	{
		OutError = FString::Printf(TEXT("Bound graph for state '%s' is not an animation state graph."), *StateNode->GetStateName());
		return false;
	}

	UAnimGraphNode_StateResult* ResultNode = StateNode->GetResultNodeInsideState();
	if (!ResultNode)
	{
		OutError = FString::Printf(TEXT("State result node not found for state '%s'."), *StateNode->GetStateName());
		return false;
	}

	UAnimationAsset* AnimationAsset = LoadAnimationForState(AnimationPath, OutError);
	if (!AnimationAsset)
	{
		return false;
	}

	UAnimGraphNode_SequencePlayer* SequenceNode = AddAnimEditorNode<UAnimGraphNode_SequencePlayer>(StateGraph, -320, 0);
	if (!SequenceNode)
	{
		OutError = TEXT("Failed to create sequence player node.");
		return false;
	}

	SequenceNode->SetAnimationAsset(AnimationAsset);
	SequenceNode->Node.SetLoopAnimation(bLoopAnimation);

	UEdGraphPin* SequenceOutput = FindFirstPinByDirection(SequenceNode, EGPD_Output);
	UEdGraphPin* ResultInput = FindFirstPinByDirection(ResultNode, EGPD_Input);
	if (!ConnectPins(StateGraph, SequenceOutput, ResultInput, OutError))
	{
		return false;
	}

	StateGraph->NotifyGraphChanged();
	return true;
}

struct FAnimStateBuildSpec
{
	FString Name;
	FString AnimationPath;
	bool bLoop = true;
	int32 X = 0;
	int32 Y = 0;
};

struct FAnimTransitionBuildSpec
{
	FString From;
	FString To;
	float CrossfadeDuration = 0.12f;
	int32 X = 0;
	int32 Y = 0;
};

void AddStringArrayField(const TSharedPtr<FJsonObject>& Object, const FString& FieldName, const TArray<FString>& Values)
{
	TArray<TSharedPtr<FJsonValue>> JsonValues;
	for (const FString& Value : Values)
	{
		JsonValues.Add(MakeShared<FJsonValueString>(Value));
	}
	Object->SetArrayField(FieldName, JsonValues);
}
} // namespace

FAIBlueprintMCPResult FAIBlueprintMCPResult::Success()
{
	FAIBlueprintMCPResult Result;
	Result.bSuccess = true;
	return Result;
}

FAIBlueprintMCPResult FAIBlueprintMCPResult::Success(TSharedPtr<FJsonObject> InData)
{
	FAIBlueprintMCPResult Result;
	Result.bSuccess = true;
	Result.Data = InData;
	return Result;
}

FAIBlueprintMCPResult FAIBlueprintMCPResult::Failure(const FString& InError)
{
	FAIBlueprintMCPResult Result;
	Result.bSuccess = false;
	Result.Error = InError;
	return Result;
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::ExecuteTool(const FString& ToolName, const TSharedPtr<FJsonObject>& Args)
{
	const FString NormalizedTool = ToolName.TrimStartAndEnd().ToLower();

	if (NormalizedTool == TEXT("create_actor_blueprint"))
	{
		return CreateActorBlueprint(Args);
	}
	if (NormalizedTool == TEXT("add_member_variable") || NormalizedTool == TEXT("add_variable"))
	{
		return AddMemberVariable(Args);
	}
	if (NormalizedTool == TEXT("add_function_graph"))
	{
		return AddFunctionGraph(Args);
	}
	if (NormalizedTool == TEXT("add_begin_play_print_string"))
	{
		return AddBeginPlayPrintString(Args);
	}
	if (NormalizedTool == TEXT("compile_blueprint"))
	{
		return CompileBlueprint(Args);
	}
	if (NormalizedTool == TEXT("describe_blueprint"))
	{
		return DescribeBlueprint(Args);
	}
	if (NormalizedTool == TEXT("create_twin_stick_movement_state_machine"))
	{
		return CreateTwinStickMovementStateMachine(Args);
	}
	if (NormalizedTool == TEXT("describe_anim_state_machine"))
	{
		return DescribeAnimStateMachine(Args);
	}

	// Command mode for richer graph-edit operations.
	TSharedPtr<FJsonObject> CommandObject = MakeShared<FJsonObject>();
	if (Args.IsValid())
	{
		for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Args->Values)
		{
			CommandObject->SetField(Pair.Key, Pair.Value);
		}
	}

	FString EmbeddedCommand;
	const bool bHasEmbeddedCommand = CommandObject->TryGetStringField(TEXT("command"), EmbeddedCommand);
	if (bHasEmbeddedCommand && NormalizedTool != TEXT("execute_blueprint_command") && NormalizedTool != TEXT("blueprint_command"))
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Embedded 'command' is only accepted through execute_blueprint_command."));
	}

	if (!CommandObject->HasField(TEXT("command")))
	{
		CommandObject->SetStringField(TEXT("command"), ToolName);
	}

	AIBlueprintMCP::FBlueprintCommand Command;
	FString ParseError;
	if (!AIBlueprintMCP::ParseCommandFromJsonObject(CommandObject, Command, ParseError))
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Unsupported tool '%s': %s"), *ToolName, *ParseError));
	}

	switch (Command.Type)
	{
	case AIBlueprintMCP::EBlueprintCommandType::CreateActorBlueprint:
	{
		const TSharedPtr<FJsonObject> Shim = MakeShared<FJsonObject>();
		Shim->SetStringField(TEXT("asset_path"), Command.BlueprintPath);
		Shim->SetStringField(TEXT("parent_class"), Command.ParentClassPath);
		return CreateActorBlueprint(Shim);
	}
	case AIBlueprintMCP::EBlueprintCommandType::AddVariable:
	{
		const TSharedPtr<FJsonObject> Shim = MakeShared<FJsonObject>();
		Shim->SetStringField(TEXT("asset_path"), Command.BlueprintPath);
		Shim->SetStringField(TEXT("name"), Command.VariableName);
		Shim->SetStringField(TEXT("type"), Command.VariableType);
		if (!Command.VariableSubType.IsEmpty())
		{
			Shim->SetStringField(TEXT("subtype"), Command.VariableSubType);
		}
		if (!Command.VariableDefaultValue.IsEmpty())
		{
			Shim->SetStringField(TEXT("default_value"), Command.VariableDefaultValue);
		}
		Shim->SetBoolField(TEXT("expose_on_spawn"), Command.bExposeOnSpawn);
		return AddMemberVariable(Shim);
	}
	case AIBlueprintMCP::EBlueprintCommandType::AddFunctionGraph:
	{
		const TSharedPtr<FJsonObject> Shim = MakeShared<FJsonObject>();
		Shim->SetStringField(TEXT("asset_path"), Command.BlueprintPath);
		Shim->SetStringField(TEXT("name"), Command.FunctionName);
		return AddFunctionGraph(Shim);
	}
	case AIBlueprintMCP::EBlueprintCommandType::FindEventGraph:
	{
		FString Error;
		UBlueprint* Blueprint = LoadBlueprintFromArgs(CommandObject, Error);
		if (!Blueprint)
		{
			return FAIBlueprintMCPResult::Failure(Error);
		}
		UEdGraph* EventGraph = FBlueprintEditorUtils::FindEventGraph(Blueprint);
		if (!EventGraph)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("EventGraph not found."));
		}
		return BuildGraphResult(EventGraph);
	}
	case AIBlueprintMCP::EBlueprintCommandType::AddPrintStringNode:
	{
		FString Error;
		UBlueprint* Blueprint = LoadBlueprintFromArgs(CommandObject, Error);
		if (!Blueprint)
		{
			return FAIBlueprintMCPResult::Failure(Error);
		}

		const FString GraphName = Command.GraphName.IsEmpty() ? TEXT("EventGraph") : Command.GraphName;
		UEdGraph* Graph = GraphName.Equals(TEXT("EventGraph"), ESearchCase::IgnoreCase) ? FBlueprintEditorUtils::FindEventGraph(Blueprint) : FindGraphByName(Blueprint, GraphName);
		if (!Graph)
		{
			return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Graph not found: %s"), *GraphName));
		}

		UFunction* PrintFunction = UKismetSystemLibrary::StaticClass()->FindFunctionByName(GET_FUNCTION_NAME_CHECKED(UKismetSystemLibrary, PrintString));
		if (!PrintFunction)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Cannot resolve UKismetSystemLibrary::PrintString."));
		}

		const FScopedTransaction Transaction(NSLOCTEXT("AIBlueprintMCP", "CommandAddPrintNode", "AI Blueprint MCP Add PrintString Node"));
		Blueprint->Modify();
		Graph->Modify();

		UK2Node_CallFunction* CallNode = NewObject<UK2Node_CallFunction>(Graph, UK2Node_CallFunction::StaticClass(), NAME_None, RF_Transactional);
		if (!CallNode)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Failed to allocate UK2Node_CallFunction."));
		}

		CallNode->CreateNewGuid();
		CallNode->PostPlacedNewNode();
		CallNode->SetFromFunction(PrintFunction);
		Graph->AddNode(CallNode, true, false);
		CallNode->AllocateDefaultPins();
		CallNode->NodePosX = FMath::RoundToInt(Command.NodePosX);
		CallNode->NodePosY = FMath::RoundToInt(Command.NodePosY);

		if (UEdGraphPin* MessagePin = CallNode->FindPin(TEXT("InString")))
		{
			MessagePin->DefaultValue = Command.Message;
		}

		Graph->NotifyGraphChanged();
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		Blueprint->MarkPackageDirty();

		const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
		Data->SetStringField(TEXT("graph"), Graph->GetName());
		Data->SetStringField(TEXT("node_guid"), CallNode->NodeGuid.ToString(EGuidFormats::DigitsWithHyphens));
		Data->SetStringField(TEXT("node_name"), CallNode->GetName());
		return FAIBlueprintMCPResult::Success(Data);
	}
	case AIBlueprintMCP::EBlueprintCommandType::ConnectExecPins:
	{
		FString Error;
		UBlueprint* Blueprint = LoadBlueprintFromArgs(CommandObject, Error);
		if (!Blueprint)
		{
			return FAIBlueprintMCPResult::Failure(Error);
		}

		const FString GraphName = Command.GraphName.IsEmpty() ? TEXT("EventGraph") : Command.GraphName;
		UEdGraph* Graph = GraphName.Equals(TEXT("EventGraph"), ESearchCase::IgnoreCase) ? FBlueprintEditorUtils::FindEventGraph(Blueprint) : FindGraphByName(Blueprint, GraphName);
		if (!Graph)
		{
			return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Graph not found: %s"), *GraphName));
		}

		UEdGraphNode* FromNode = FindNodeByToken(Graph, Command.FromNodeToken);
		UEdGraphNode* ToNode = FindNodeByToken(Graph, Command.ToNodeToken);
		if (!FromNode || !ToNode)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Cannot resolve from_node/to_node."));
		}

		const FString FromPinName = Command.FromPinName.IsEmpty() ? UEdGraphSchema_K2::PN_Then.ToString() : Command.FromPinName;
		const FString ToPinName = Command.ToPinName.IsEmpty() ? UEdGraphSchema_K2::PN_Execute.ToString() : Command.ToPinName;
		UEdGraphPin* FromPin = FindExecPin(FromNode, FromPinName, EGPD_Output);
		UEdGraphPin* ToPin = FindExecPin(ToNode, ToPinName, EGPD_Input);
		if (!FromPin || !ToPin)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Cannot resolve exec pins."));
		}

		const UEdGraphSchema* Schema = Graph->GetSchema();
		if (!Schema)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Graph schema is null."));
		}

		const FScopedTransaction Transaction(NSLOCTEXT("AIBlueprintMCP", "CommandConnectExecPins", "AI Blueprint MCP Connect Exec Pins"));
		Blueprint->Modify();
		Graph->Modify();

		if (!Schema->TryCreateConnection(FromPin, ToPin))
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Schema refused pin connection."));
		}

		Graph->NotifyGraphChanged();
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		Blueprint->MarkPackageDirty();
		return BuildGraphResult(Graph);
	}
	case AIBlueprintMCP::EBlueprintCommandType::CompileBlueprint:
	{
		const TSharedPtr<FJsonObject> Shim = MakeShared<FJsonObject>();
		Shim->SetStringField(TEXT("asset_path"), Command.BlueprintPath);
		Shim->SetBoolField(TEXT("save"), Command.bSaveAfterCompile);
		return CompileBlueprint(Shim);
	}
	case AIBlueprintMCP::EBlueprintCommandType::SaveBlueprint:
	{
		FString Error;
		UBlueprint* Blueprint = LoadBlueprintFromArgs(CommandObject, Error);
		if (!Blueprint)
		{
			return FAIBlueprintMCPResult::Failure(Error);
		}

		if (!SaveBlueprint(Blueprint, Error))
		{
			return FAIBlueprintMCPResult::Failure(Error);
		}
		return FAIBlueprintMCPResult::Success();
	}
	default:
		return FAIBlueprintMCPResult::Failure(TEXT("Unsupported command."));
	}
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::CreateActorBlueprint(const TSharedPtr<FJsonObject>& Args)
{
	const FString AssetPath = ReadStringArg(Args, {TEXT("asset_path"), TEXT("blueprint"), TEXT("blueprint_path")});
	if (AssetPath.IsEmpty())
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Missing required arg 'asset_path'."));
	}
	if (!FPackageName::IsValidLongPackageName(AssetPath))
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Invalid package path: %s"), *AssetPath));
	}

	FString PathError;
	if (!IsAllowedAssetPath(AssetPath, PathError))
	{
		return FAIBlueprintMCPResult::Failure(PathError);
	}

	const FString ParentClassPath = ReadStringArg(Args, {TEXT("parent_class"), TEXT("parent_class_path")}, TEXT("/Script/Engine.Actor"));
	UClass* ParentClass = nullptr;
	if (!TryResolveClass(ParentClassPath, ParentClass))
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Cannot resolve parent_class: %s"), *ParentClassPath));
	}
	if (!ParentClass->IsChildOf(AActor::StaticClass()))
	{
		return FAIBlueprintMCPResult::Failure(TEXT("create_actor_blueprint only supports Actor-derived parent classes."));
	}

	const FString ObjectPath = ToObjectPath(AssetPath);
	if (FindObject<UBlueprint>(nullptr, *ObjectPath) || LoadObject<UBlueprint>(nullptr, *ObjectPath))
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Blueprint already exists: %s"), *ObjectPath));
	}

	const FScopedTransaction Transaction(NSLOCTEXT("AIBlueprintMCP", "CreateActorBlueprint", "AI Blueprint MCP Create Actor Blueprint"));

	const FString AssetName = FPackageName::GetLongPackageAssetName(AssetPath);
	UPackage* Package = CreatePackage(*AssetPath);
	if (!Package)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Failed to create package."));
	}

	Package->Modify();

	UBlueprint* Blueprint = FKismetEditorUtilities::CreateBlueprint(
		ParentClass,
		Package,
		FName(*AssetName),
		BPTYPE_Normal,
		UBlueprint::StaticClass(),
		UBlueprintGeneratedClass::StaticClass(),
		FName(TEXT("AIBlueprintMCP"))
	);
	if (!Blueprint)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("CreateBlueprint returned null."));
	}

	FAssetRegistryModule::AssetCreated(Blueprint);
	Blueprint->MarkPackageDirty();

	const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("asset_path"), AssetPath);
	Data->SetStringField(TEXT("object_path"), Blueprint->GetPathName());
	return FAIBlueprintMCPResult::Success(Data);
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::AddMemberVariable(const TSharedPtr<FJsonObject>& Args)
{
	FString Error;
	UBlueprint* Blueprint = LoadBlueprintFromArgs(Args, Error);
	if (!Blueprint)
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	const FString VariableNameString = ReadStringArg(Args, {TEXT("name"), TEXT("variable_name")});
	if (VariableNameString.IsEmpty())
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Missing required arg 'name'."));
	}
	if (!ValidateKismetName(Blueprint, VariableNameString, Error))
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	const FString TypeName = ReadStringArg(Args, {TEXT("type"), TEXT("variable_type")});
	if (TypeName.IsEmpty())
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Missing required arg 'type'."));
	}

	const FName VariableName(*VariableNameString);
	if (FBlueprintEditorUtils::FindNewVariableIndex(Blueprint, VariableName) != INDEX_NONE)
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Variable already exists: %s"), *VariableNameString));
	}

	FEdGraphPinType PinType;
	if (!ParseVariablePinType(TypeName, PinType, Error))
	{
		const FString SubType = ReadStringArg(Args, {TEXT("subtype"), TEXT("variable_subtype")});
		if (TypeName.Equals(TEXT("object"), ESearchCase::IgnoreCase) || TypeName.Equals(TEXT("class"), ESearchCase::IgnoreCase))
		{
			UClass* SubClass = nullptr;
			if (!TryResolveClass(SubType, SubClass))
			{
				return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Unsupported subtype class: %s"), *SubType));
			}
			PinType.PinCategory = TypeName.Equals(TEXT("class"), ESearchCase::IgnoreCase) ? UEdGraphSchema_K2::PC_Class : UEdGraphSchema_K2::PC_Object;
			PinType.PinSubCategoryObject = SubClass;
		}
		else
		{
			return FAIBlueprintMCPResult::Failure(Error);
		}
	}

	const FString DefaultValue = ReadStringArg(Args, {TEXT("default_value"), TEXT("variable_default_value")});
	const bool bExposeOnSpawn = ReadBoolArg(Args, {TEXT("expose_on_spawn")}, false);

	const FScopedTransaction Transaction(NSLOCTEXT("AIBlueprintMCP", "AddMemberVariable", "AI Blueprint MCP Add Member Variable"));
	Blueprint->Modify();

	FBlueprintEditorUtils::AddMemberVariable(Blueprint, VariableName, PinType, DefaultValue);
	if (bExposeOnSpawn)
	{
		FBlueprintEditorUtils::SetBlueprintVariableMetaData(Blueprint, VariableName, nullptr, FName(TEXT("ExposeOnSpawn")), TEXT("true"));
	}

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	Blueprint->MarkPackageDirty();

	const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("name"), VariableNameString);
	Data->SetStringField(TEXT("type"), TypeName);
	return FAIBlueprintMCPResult::Success(Data);
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::AddFunctionGraph(const TSharedPtr<FJsonObject>& Args)
{
	FString Error;
	UBlueprint* Blueprint = LoadBlueprintFromArgs(Args, Error);
	if (!Blueprint)
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	const FString GraphNameString = ReadStringArg(Args, {TEXT("name"), TEXT("function_name"), TEXT("function")});
	if (GraphNameString.IsEmpty())
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Missing required arg 'name'."));
	}
	if (!ValidateKismetName(Blueprint, GraphNameString, Error))
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	if (FindGraphByName(Blueprint, GraphNameString))
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Graph already exists: %s"), *GraphNameString));
	}

	const FScopedTransaction Transaction(NSLOCTEXT("AIBlueprintMCP", "AddFunctionGraph", "AI Blueprint MCP Add Function Graph"));
	Blueprint->Modify();

	UEdGraph* NewGraph = FBlueprintEditorUtils::CreateNewGraph(Blueprint, FName(*GraphNameString), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
	if (!NewGraph)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("CreateNewGraph failed."));
	}

	FBlueprintEditorUtils::AddFunctionGraph(Blueprint, NewGraph, true, static_cast<UClass*>(nullptr));
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	Blueprint->MarkPackageDirty();

	return BuildGraphResult(NewGraph);
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::AddBeginPlayPrintString(const TSharedPtr<FJsonObject>& Args)
{
	FString Error;
	UBlueprint* Blueprint = LoadBlueprintFromArgs(Args, Error);
	if (!Blueprint)
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	UEdGraph* EventGraph = FindOrCreateEventGraph(Blueprint);
	if (!EventGraph)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Unable to find or create EventGraph."));
	}

	const FString Message = ReadStringArg(Args, {TEXT("message"), TEXT("text")}, TEXT("Hello from AIBlueprintMCP"));
	const int32 NodePosX = FMath::RoundToInt(ReadNumberArg(Args, {TEXT("x"), TEXT("node_pos_x")}, 300.0));
	const int32 NodePosY = FMath::RoundToInt(ReadNumberArg(Args, {TEXT("y"), TEXT("node_pos_y")}, 0.0));

	const TSharedPtr<FJsonObject> CommandArgs = MakeShared<FJsonObject>();
	CommandArgs->SetStringField(TEXT("command"), TEXT("add_print_string_node"));
	CommandArgs->SetStringField(TEXT("blueprint"), ToObjectPath(ReadStringArg(Args, {TEXT("asset_path"), TEXT("blueprint"), TEXT("blueprint_path")})));
	CommandArgs->SetStringField(TEXT("graph"), EventGraph->GetName());
	CommandArgs->SetStringField(TEXT("message"), Message);
	CommandArgs->SetNumberField(TEXT("x"), NodePosX);
	CommandArgs->SetNumberField(TEXT("y"), NodePosY);

	FAIBlueprintMCPResult NodeResult = ExecuteTool(TEXT("add_print_string_node"), CommandArgs);
	if (!NodeResult.bSuccess || !NodeResult.Data.IsValid())
	{
		return NodeResult;
	}

	const FString NodeGuid = ReadStringArg(NodeResult.Data, {TEXT("node_guid")});
	if (NodeGuid.IsEmpty())
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Failed to get print node guid."));
	}

	UEdGraphNode* PrintNode = FindNodeByToken(EventGraph, NodeGuid);
	if (!PrintNode)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Failed to resolve created print node."));
	}

	UEdGraphNode* BeginPlayNode = nullptr;
	for (UEdGraphNode* Node : EventGraph->Nodes)
	{
		if (UK2Node_Event* EventNode = Cast<UK2Node_Event>(Node))
		{
			if (EventNode->GetFunctionName() == FName(TEXT("ReceiveBeginPlay")))
			{
				BeginPlayNode = EventNode;
				break;
			}
		}
	}
	if (!BeginPlayNode)
	{
		BeginPlayNode = FindNodeByToken(EventGraph, TEXT("BeginPlay"));
	}
	if (!BeginPlayNode)
	{
		const FScopedTransaction Transaction(NSLOCTEXT("AIBlueprintMCP", "AddBeginPlayNode", "AI Blueprint MCP Add BeginPlay Event"));
		Blueprint->Modify();
		EventGraph->Modify();

		UK2Node_Event* EventNode = NewObject<UK2Node_Event>(EventGraph, UK2Node_Event::StaticClass(), NAME_None, RF_Transactional);
		if (!EventNode)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Failed to allocate BeginPlay event node."));
		}

		EventNode->EventReference.SetExternalMember(FName(TEXT("ReceiveBeginPlay")), AActor::StaticClass());
		EventNode->bOverrideFunction = true;
		EventNode->NodePosX = NodePosX - 320;
		EventNode->NodePosY = NodePosY;
		EventGraph->AddNode(EventNode, true, false);
		EventNode->CreateNewGuid();
		EventNode->PostPlacedNewNode();
		EventNode->AllocateDefaultPins();
		EventGraph->NotifyGraphChanged();
		FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
		Blueprint->MarkPackageDirty();
		BeginPlayNode = EventNode;
	}

	const TSharedPtr<FJsonObject> ConnectArgs = MakeShared<FJsonObject>();
	ConnectArgs->SetStringField(TEXT("command"), TEXT("connect_exec_pins"));
	ConnectArgs->SetStringField(TEXT("blueprint"), ToObjectPath(ReadStringArg(Args, {TEXT("asset_path"), TEXT("blueprint"), TEXT("blueprint_path")})));
	ConnectArgs->SetStringField(TEXT("graph"), EventGraph->GetName());
	ConnectArgs->SetStringField(TEXT("from_node"), BeginPlayNode->NodeGuid.ToString(EGuidFormats::DigitsWithHyphens));
	ConnectArgs->SetStringField(TEXT("to_node"), PrintNode->NodeGuid.ToString(EGuidFormats::DigitsWithHyphens));
	ConnectArgs->SetStringField(TEXT("from_pin"), UEdGraphSchema_K2::PN_Then.ToString());
	ConnectArgs->SetStringField(TEXT("to_pin"), UEdGraphSchema_K2::PN_Execute.ToString());

	FAIBlueprintMCPResult ConnectResult = ExecuteTool(TEXT("connect_exec_pins"), ConnectArgs);
	if (!ConnectResult.bSuccess)
	{
		return ConnectResult;
	}

	return NodeResult;
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::CompileBlueprint(const TSharedPtr<FJsonObject>& Args)
{
	FString Error;
	UBlueprint* Blueprint = LoadBlueprintFromArgs(Args, Error);
	if (!Blueprint)
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	if (Blueprint->Status == BS_Error)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Compile failed (Blueprint status = BS_Error)."));
	}

	const bool bSaveAfterCompile = ReadBoolArg(Args, {TEXT("save"), TEXT("save_after_compile")}, false);
	if (bSaveAfterCompile && !SaveBlueprint(Blueprint, Error))
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("status"), TEXT("compiled"));
	Data->SetStringField(TEXT("blueprint"), Blueprint->GetPathName());
	return FAIBlueprintMCPResult::Success(Data);
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::DescribeBlueprint(const TSharedPtr<FJsonObject>& Args)
{
	FString Error;
	UBlueprint* Blueprint = LoadBlueprintFromArgs(Args, Error);
	if (!Blueprint)
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("blueprint"), Blueprint->GetPathName());

	TArray<TSharedPtr<FJsonValue>> GraphNames;
	for (UEdGraph* Graph : Blueprint->UbergraphPages)
	{
		if (Graph)
		{
			GraphNames.Add(MakeShared<FJsonValueString>(Graph->GetName()));
		}
	}
	for (UEdGraph* Graph : Blueprint->FunctionGraphs)
	{
		if (Graph)
		{
			GraphNames.Add(MakeShared<FJsonValueString>(Graph->GetName()));
		}
	}
	Data->SetArrayField(TEXT("graphs"), GraphNames);

	TArray<TSharedPtr<FJsonValue>> Variables;
	for (const FBPVariableDescription& VarDesc : Blueprint->NewVariables)
	{
		Variables.Add(MakeShared<FJsonValueString>(VarDesc.VarName.ToString()));
	}
	Data->SetArrayField(TEXT("variables"), Variables);

	return FAIBlueprintMCPResult::Success(Data);
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::CreateTwinStickMovementStateMachine(const TSharedPtr<FJsonObject>& Args)
{
	FString Error;
	UBlueprint* LoadedBlueprint = LoadBlueprintFromArgs(Args, Error);
	if (!LoadedBlueprint)
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	UAnimBlueprint* AnimBlueprint = Cast<UAnimBlueprint>(LoadedBlueprint);
	if (!AnimBlueprint)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Blueprint is not an AnimBlueprint."));
	}

	const FString MachineName = ReadStringArg(Args, {TEXT("machine_name"), TEXT("state_machine")}, TEXT("MovementStateMachine"));
	const FString ParentClassPath = ReadStringArg(Args, {TEXT("parent_class"), TEXT("anim_instance_class")}, TEXT("/Script/AAA58.TwinStickAnimInstance"));

	UClass* ParentClass = nullptr;
	if (!TryResolveClass(ParentClassPath, ParentClass))
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Cannot resolve AnimBlueprint parent class: %s"), *ParentClassPath));
	}

	if (!ParentClass->IsChildOf(UAnimInstance::StaticClass()))
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Parent class is not an AnimInstance: %s"), *ParentClassPath));
	}

	TArray<UAnimationGraph*> AnimationGraphs;
	UAnimationBlueprintLibrary::GetAnimationGraphs(AnimBlueprint, AnimationGraphs);

	UAnimationGraph* AnimGraph = nullptr;
	for (UAnimationGraph* CandidateGraph : AnimationGraphs)
	{
		if (CandidateGraph && CandidateGraph->GetName().Equals(TEXT("AnimGraph"), ESearchCase::IgnoreCase))
		{
			AnimGraph = CandidateGraph;
			break;
		}
	}

	if (!AnimGraph && AnimationGraphs.Num() > 0)
	{
		AnimGraph = AnimationGraphs[0];
	}

	if (!AnimGraph)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("AnimGraph not found on AnimBlueprint."));
	}

	const FScopedTransaction Transaction(NSLOCTEXT("AIBlueprintMCP", "CreateTwinStickMovementStateMachine", "AI Blueprint MCP Create Twin Stick Movement State Machine"));
	AnimBlueprint->Modify();
	AnimGraph->Modify();

	if (AnimBlueprint->ParentClass != ParentClass)
	{
		AnimBlueprint->ParentClass = ParentClass;
	}

	UAnimGraphNode_StateMachine* StateMachineNode = FindStateMachineNode(AnimGraph, MachineName);
	bool bCreatedStateMachine = false;

	if (!StateMachineNode)
	{
		StateMachineNode = AddAnimEditorNode<UAnimGraphNode_StateMachine>(AnimGraph, -320, 0);
		if (!StateMachineNode || !StateMachineNode->EditorStateMachineGraph)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Failed to create animation state machine node."));
		}

		FBlueprintEditorUtils::RenameGraph(StateMachineNode->EditorStateMachineGraph, MachineName);
		StateMachineNode->OnRenameNode(MachineName);
		bCreatedStateMachine = true;

		UAnimGraphNode_Root* RootNode = FindAnimRootNode(AnimGraph);
		if (!RootNode)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("AnimGraph root node not found."));
		}

		UEdGraphPin* StateMachineOutput = FindFirstPinByDirection(StateMachineNode, EGPD_Output);
		UEdGraphPin* RootInput = FindFirstPinByDirection(RootNode, EGPD_Input);
		if (!ConnectPins(AnimGraph, StateMachineOutput, RootInput, Error))
		{
			return FAIBlueprintMCPResult::Failure(Error);
		}

		UAnimationStateMachineGraph* StateMachineGraph = StateMachineNode->EditorStateMachineGraph;
		StateMachineGraph->Modify();

		const TArray<FAnimStateBuildSpec> StateSpecs = {
			{TEXT("Idle"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Stand1"), true, 0, 0},
			{TEXT("Start"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Walk_F"), false, 320, -160},
			{TEXT("Move"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Run_F"), true, 640, -160},
			{TEXT("Stop"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Stop_Run_L"), false, 960, 0},
			{TEXT("TurnLeft"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Stand1_Turn_L90D"), false, 320, 170},
			{TEXT("TurnRight"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Stand1_Turn_R90D"), false, 320, 430},
			{TEXT("JumpStart"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Jump_Run_RF"), false, 320, -430},
			{TEXT("InAir"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Jump_Loop"), true, 640, -430},
			{TEXT("Land"), TEXT("/Game/Characters/Linnai/Anim/BaseAnim/Land_Light"), false, 960, -430}
		};

		TMap<FString, UAnimStateNode*> StateNodes;
		TArray<FString> CreatedStates;
		for (const FAnimStateBuildSpec& Spec : StateSpecs)
		{
			UAnimStateNode* StateNode = AddAnimEditorNode<UAnimStateNode>(StateMachineGraph, Spec.X, Spec.Y);
			if (!StateNode)
			{
				return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Failed to create state '%s'."), *Spec.Name));
			}

			StateNode->OnRenameNode(Spec.Name);
			if (StateNode->BoundGraph)
			{
				FBlueprintEditorUtils::RenameGraph(StateNode->BoundGraph, Spec.Name);
			}

			if (!FillStateWithSequence(StateNode, Spec.AnimationPath, Spec.bLoop, Error))
			{
				return FAIBlueprintMCPResult::Failure(Error);
			}

			StateNodes.Add(Spec.Name, StateNode);
			CreatedStates.Add(Spec.Name);
		}

		UAnimStateEntryNode* EntryNode = FindStateEntryNode(StateMachineGraph);
		UAnimStateNode** IdleState = StateNodes.Find(TEXT("Idle"));
		if (!EntryNode || !IdleState || !*IdleState)
		{
			return FAIBlueprintMCPResult::Failure(TEXT("Could not resolve state machine entry or Idle state."));
		}

		if (!ConnectPins(StateMachineGraph, EntryNode->GetOutputPin(), (*IdleState)->GetInputPin(), Error))
		{
			return FAIBlueprintMCPResult::Failure(Error);
		}

		const TArray<FAnimTransitionBuildSpec> TransitionSpecs = {
			{TEXT("Idle"), TEXT("Start"), 0.12f, 170, -80},
			{TEXT("Idle"), TEXT("TurnLeft"), 0.12f, 170, 90},
			{TEXT("Idle"), TEXT("TurnRight"), 0.12f, 170, 230},
			{TEXT("Idle"), TEXT("JumpStart"), 0.06f, 170, -250},

			{TEXT("Start"), TEXT("Move"), 0.12f, 480, -160},
			{TEXT("Start"), TEXT("Idle"), 0.10f, 170, -10},
			{TEXT("Start"), TEXT("JumpStart"), 0.06f, 320, -300},

			{TEXT("Move"), TEXT("Stop"), 0.12f, 800, -80},
			{TEXT("Move"), TEXT("JumpStart"), 0.06f, 620, -300},

			{TEXT("Stop"), TEXT("Idle"), 0.12f, 800, 50},
			{TEXT("Stop"), TEXT("Start"), 0.12f, 650, 50},
			{TEXT("Stop"), TEXT("JumpStart"), 0.06f, 960, -250},

			{TEXT("TurnLeft"), TEXT("Idle"), 0.12f, 170, 160},
			{TEXT("TurnLeft"), TEXT("Start"), 0.12f, 330, 40},
			{TEXT("TurnLeft"), TEXT("JumpStart"), 0.06f, 330, -160},

			{TEXT("TurnRight"), TEXT("Idle"), 0.12f, 170, 360},
			{TEXT("TurnRight"), TEXT("Start"), 0.12f, 330, 300},
			{TEXT("TurnRight"), TEXT("JumpStart"), 0.06f, 330, -40},

			{TEXT("JumpStart"), TEXT("InAir"), 0.08f, 480, -430},
			{TEXT("InAir"), TEXT("Land"), 0.08f, 800, -430},
			{TEXT("Land"), TEXT("Idle"), 0.12f, 800, -220},
			{TEXT("Land"), TEXT("Start"), 0.12f, 650, -300}
		};

		TArray<FString> CreatedTransitions;
		for (const FAnimTransitionBuildSpec& Spec : TransitionSpecs)
		{
			UAnimStateNode** FromNode = StateNodes.Find(Spec.From);
			UAnimStateNode** ToNode = StateNodes.Find(Spec.To);
			if (!FromNode || !ToNode || !*FromNode || !*ToNode)
			{
				return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Could not resolve transition '%s' -> '%s'."), *Spec.From, *Spec.To));
			}

			UAnimStateTransitionNode* TransitionNode = AddAnimEditorNode<UAnimStateTransitionNode>(StateMachineGraph, Spec.X, Spec.Y);
			if (!TransitionNode)
			{
				return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("Failed to create transition '%s' -> '%s'."), *Spec.From, *Spec.To));
			}

			TransitionNode->CrossfadeDuration = Spec.CrossfadeDuration;
			TransitionNode->CreateConnections(*FromNode, *ToNode);
			if (TransitionNode->BoundGraph)
			{
				FBlueprintEditorUtils::RenameGraph(TransitionNode->BoundGraph, FString::Printf(TEXT("%sTo%s_Rule"), *Spec.From, *Spec.To));
			}

			CreatedTransitions.Add(FString::Printf(TEXT("%s->%s"), *Spec.From, *Spec.To));
		}

		StateMachineGraph->NotifyGraphChanged();
		AnimGraph->NotifyGraphChanged();
	}

	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(AnimBlueprint);
	FKismetEditorUtilities::CompileBlueprint(AnimBlueprint);
	if (AnimBlueprint->Status == BS_Error)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("AnimBlueprint compile failed after state machine creation."));
	}

	if (!SaveBlueprint(AnimBlueprint, Error))
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("blueprint"), AnimBlueprint->GetPathName());
	Data->SetStringField(TEXT("parent_class"), ParentClass->GetPathName());
	Data->SetStringField(TEXT("machine"), MachineName);
	Data->SetBoolField(TEXT("created"), bCreatedStateMachine);
	if (StateMachineNode && StateMachineNode->EditorStateMachineGraph)
	{
		Data->SetStringField(TEXT("machine_graph"), StateMachineNode->EditorStateMachineGraph->GetPathName());
	}
	return FAIBlueprintMCPResult::Success(Data);
}

FAIBlueprintMCPResult FAIBlueprintMCPBlueprintService::DescribeAnimStateMachine(const TSharedPtr<FJsonObject>& Args)
{
	FString Error;
	UBlueprint* LoadedBlueprint = LoadBlueprintFromArgs(Args, Error);
	if (!LoadedBlueprint)
	{
		return FAIBlueprintMCPResult::Failure(Error);
	}

	UAnimBlueprint* AnimBlueprint = Cast<UAnimBlueprint>(LoadedBlueprint);
	if (!AnimBlueprint)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("Blueprint is not an AnimBlueprint."));
	}

	const FString MachineName = ReadStringArg(Args, {TEXT("machine_name"), TEXT("state_machine")}, TEXT("MovementStateMachine"));

	TArray<UAnimationGraph*> AnimationGraphs;
	UAnimationBlueprintLibrary::GetAnimationGraphs(AnimBlueprint, AnimationGraphs);

	UAnimationGraph* AnimGraph = nullptr;
	for (UAnimationGraph* CandidateGraph : AnimationGraphs)
	{
		if (CandidateGraph && CandidateGraph->GetName().Equals(TEXT("AnimGraph"), ESearchCase::IgnoreCase))
		{
			AnimGraph = CandidateGraph;
			break;
		}
	}

	if (!AnimGraph && AnimationGraphs.Num() > 0)
	{
		AnimGraph = AnimationGraphs[0];
	}

	if (!AnimGraph)
	{
		return FAIBlueprintMCPResult::Failure(TEXT("AnimGraph not found on AnimBlueprint."));
	}

	UAnimGraphNode_StateMachine* StateMachineNode = FindStateMachineNode(AnimGraph, MachineName);
	if (!StateMachineNode || !StateMachineNode->EditorStateMachineGraph)
	{
		return FAIBlueprintMCPResult::Failure(FString::Printf(TEXT("State machine not found: %s"), *MachineName));
	}

	TArray<FString> StateNames;
	TArray<FString> TransitionNames;
	const TSharedPtr<FJsonObject> StateAssets = MakeShared<FJsonObject>();
	int32 SequencePlayerCount = 0;

	for (UEdGraphNode* Node : StateMachineNode->EditorStateMachineGraph->Nodes)
	{
		if (UAnimStateNode* StateNode = Cast<UAnimStateNode>(Node))
		{
			const FString StateName = StateNode->GetStateName();
			StateNames.Add(StateName);

			FString AssetName;
			if (StateNode->BoundGraph)
			{
				for (UEdGraphNode* StateGraphNode : StateNode->BoundGraph->Nodes)
				{
					UAnimGraphNode_SequencePlayer* SequenceNode = Cast<UAnimGraphNode_SequencePlayer>(StateGraphNode);
					if (!SequenceNode)
					{
						continue;
					}

					++SequencePlayerCount;
					if (UAnimationAsset* AnimationAsset = SequenceNode->GetAnimationAsset())
					{
						AssetName = AnimationAsset->GetPathName();
					}
					break;
				}
			}

			StateAssets->SetStringField(StateName, AssetName);
		}
		else if (UAnimStateTransitionNode* TransitionNode = Cast<UAnimStateTransitionNode>(Node))
		{
			const UAnimStateNodeBase* PreviousState = TransitionNode->GetPreviousState();
			const UAnimStateNodeBase* NextState = TransitionNode->GetNextState();
			TransitionNames.Add(FString::Printf(
				TEXT("%s->%s"),
				PreviousState ? *PreviousState->GetStateName() : TEXT("<none>"),
				NextState ? *NextState->GetStateName() : TEXT("<none>")
			));
		}
	}

	StateNames.Sort();
	TransitionNames.Sort();

	const TSharedPtr<FJsonObject> Data = MakeShared<FJsonObject>();
	Data->SetStringField(TEXT("blueprint"), AnimBlueprint->GetPathName());
	Data->SetStringField(TEXT("parent_class"), AnimBlueprint->ParentClass ? AnimBlueprint->ParentClass->GetPathName() : FString());
	Data->SetStringField(TEXT("anim_graph"), AnimGraph->GetPathName());
	Data->SetStringField(TEXT("machine"), MachineName);
	Data->SetStringField(TEXT("machine_graph"), StateMachineNode->EditorStateMachineGraph->GetPathName());
	Data->SetNumberField(TEXT("state_count"), StateNames.Num());
	Data->SetNumberField(TEXT("transition_count"), TransitionNames.Num());
	Data->SetNumberField(TEXT("sequence_player_count"), SequencePlayerCount);
	Data->SetObjectField(TEXT("state_assets"), StateAssets);
	AddStringArrayField(Data, TEXT("states"), StateNames);
	AddStringArrayField(Data, TEXT("transitions"), TransitionNames);
	return FAIBlueprintMCPResult::Success(Data);
}

UBlueprint* FAIBlueprintMCPBlueprintService::LoadBlueprintFromArgs(const TSharedPtr<FJsonObject>& Args, FString& OutError)
{
	const FString AssetPath = ReadStringArg(Args, {TEXT("asset_path"), TEXT("blueprint"), TEXT("blueprint_path"), TEXT("object_path")});
	if (AssetPath.IsEmpty())
	{
		OutError = TEXT("Missing blueprint path field: asset_path/blueprint/blueprint_path.");
		return nullptr;
	}

	const FString ObjectPath = ToObjectPath(AssetPath);
	const FString PackagePath = FPackageName::ObjectPathToPackageName(ObjectPath);
	if (!IsAllowedAssetPath(PackagePath, OutError))
	{
		return nullptr;
	}

	if (UBlueprint* Existing = FindObject<UBlueprint>(nullptr, *ObjectPath))
	{
		return Existing;
	}

	if (UBlueprint* Loaded = LoadObject<UBlueprint>(nullptr, *ObjectPath))
	{
		return Loaded;
	}

	OutError = FString::Printf(TEXT("Could not load blueprint: %s"), *ObjectPath);
	return nullptr;
}

UEdGraph* FAIBlueprintMCPBlueprintService::FindOrCreateEventGraph(UBlueprint* Blueprint)
{
	if (!Blueprint)
	{
		return nullptr;
	}

	if (UEdGraph* EventGraph = FBlueprintEditorUtils::FindEventGraph(Blueprint))
	{
		return EventGraph;
	}

	// For Actor Blueprint this should typically already exist; create fallback graph for robustness.
	UEdGraph* NewEventGraph = FBlueprintEditorUtils::CreateNewGraph(Blueprint, FName(TEXT("EventGraph")), UEdGraph::StaticClass(), UEdGraphSchema_K2::StaticClass());
	if (!NewEventGraph)
	{
		return nullptr;
	}

	FBlueprintEditorUtils::AddUbergraphPage(Blueprint, NewEventGraph);
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	return NewEventGraph;
}

FString FAIBlueprintMCPBlueprintService::ToObjectPath(const FString& AssetPath)
{
	FString Path = AssetPath.TrimStartAndEnd();
	if (Path.IsEmpty())
	{
		return FString();
	}

	if (Path.Contains(TEXT(".")))
	{
		return Path;
	}

	if (!FPackageName::IsValidLongPackageName(Path))
	{
		return Path;
	}

	const FString AssetName = FPackageName::GetLongPackageAssetName(Path);
	return FString::Printf(TEXT("%s.%s"), *Path, *AssetName);
}

bool FAIBlueprintMCPBlueprintService::IsAllowedAssetPath(const FString& AssetPath, FString& OutError)
{
	if (!AssetPath.StartsWith(TEXT("/Game/")) && AssetPath != TEXT("/Game"))
	{
		OutError = FString::Printf(TEXT("Asset path '%s' is outside the allowed /Game content root."), *AssetPath);
		return false;
	}

	if (AssetPath.Contains(TEXT("..")))
	{
		OutError = FString::Printf(TEXT("Asset path '%s' contains invalid traversal segments."), *AssetPath);
		return false;
	}

	return true;
}

bool FAIBlueprintMCPBlueprintService::ParseVariablePinType(const FString& TypeName, FEdGraphPinType& OutPinType, FString& OutError)
{
	const FString TypeLower = TypeName.TrimStartAndEnd().ToLower();
	OutPinType = FEdGraphPinType();

	if (TypeLower == TEXT("bool") || TypeLower == TEXT("boolean"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Boolean;
		return true;
	}
	if (TypeLower == TEXT("byte"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Byte;
		return true;
	}
	if (TypeLower == TEXT("int") || TypeLower == TEXT("int32") || TypeLower == TEXT("integer"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Int;
		return true;
	}
	if (TypeLower == TEXT("int64"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Int64;
		return true;
	}
	if (TypeLower == TEXT("float"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Real;
		OutPinType.PinSubCategory = UEdGraphSchema_K2::PC_Float;
		return true;
	}
	if (TypeLower == TEXT("double"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Real;
		OutPinType.PinSubCategory = UEdGraphSchema_K2::PC_Double;
		return true;
	}
	if (TypeLower == TEXT("name"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Name;
		return true;
	}
	if (TypeLower == TEXT("string"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_String;
		return true;
	}
	if (TypeLower == TEXT("text"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Text;
		return true;
	}
	if (TypeLower == TEXT("vector"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Struct;
		OutPinType.PinSubCategoryObject = TBaseStructure<FVector>::Get();
		return true;
	}
	if (TypeLower == TEXT("rotator"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Struct;
		OutPinType.PinSubCategoryObject = TBaseStructure<FRotator>::Get();
		return true;
	}
	if (TypeLower == TEXT("transform"))
	{
		OutPinType.PinCategory = UEdGraphSchema_K2::PC_Struct;
		OutPinType.PinSubCategoryObject = TBaseStructure<FTransform>::Get();
		return true;
	}
	if (TypeLower == TEXT("object") || TypeLower == TEXT("class"))
	{
		OutError = TEXT("object/class requires subtype class path.");
		return false;
	}

	OutError = FString::Printf(TEXT("Unsupported variable type: %s"), *TypeName);
	return false;
}

bool FAIBlueprintMCPBlueprintService::SaveBlueprint(UBlueprint* Blueprint, FString& OutError)
{
	if (!Blueprint)
	{
		OutError = TEXT("Blueprint is null.");
		return false;
	}

	UPackage* Package = Blueprint->GetOutermost();
	if (!Package)
	{
		OutError = TEXT("Blueprint package is null.");
		return false;
	}

	const FString PackageName = Package->GetName();
	if (!FPackageName::IsValidLongPackageName(PackageName))
	{
		OutError = FString::Printf(TEXT("Invalid package name: %s"), *PackageName);
		return false;
	}

	const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
	FSavePackageArgs SaveArgs;
	SaveArgs.TopLevelFlags = RF_Public | RF_Standalone;
	SaveArgs.SaveFlags = SAVE_None;

	if (!UPackage::SavePackage(Package, nullptr, *Filename, SaveArgs))
	{
		OutError = FString::Printf(TEXT("SavePackage failed: %s"), *Filename);
		return false;
	}

	return true;
}
