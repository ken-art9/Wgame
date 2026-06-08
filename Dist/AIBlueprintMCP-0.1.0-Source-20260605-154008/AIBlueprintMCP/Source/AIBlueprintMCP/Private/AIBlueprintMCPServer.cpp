#include "AIBlueprintMCPServer.h"

#include "AIBlueprintMCPBlueprintService.h"
#include "AIBlueprintMCPJson.h"
#include "Async/Async.h"
#include "Dom/JsonObject.h"
#include "HttpPath.h"
#include "HttpServerModule.h"
#include "HttpServerResponse.h"
#include "IHttpRouter.h"
#include "IPAddress.h"
#include "Misc/ConfigCacheIni.h"
#include "Containers/StringConv.h"

DEFINE_LOG_CATEGORY_STATIC(LogAIBlueprintMCPServer, Log, All);

namespace
{
	const TCHAR* ConfigSection = TEXT("AIBlueprintMCP");
	const TCHAR* JsonMimeType = TEXT("application/json");
	constexpr int32 MaxBodyBytes = 256 * 1024;

	FString HeaderValue(const FHttpServerRequest& Request, const FString& HeaderName)
	{
		for (const TPair<FString, TArray<FString>>& Header : Request.Headers)
		{
			if (Header.Key.Equals(HeaderName, ESearchCase::IgnoreCase))
			{
				return Header.Value.Num() > 0 ? Header.Value[0] : FString();
			}
		}

		return FString();
	}
}

FAIBlueprintMCPServer::FAIBlueprintMCPServer()
{
	LoadConfig();
}

FAIBlueprintMCPServer::~FAIBlueprintMCPServer()
{
	Stop();
}

void FAIBlueprintMCPServer::Start()
{
	if (bStarted || !bAutoStart)
	{
		return;
	}

	FHttpServerModule& HttpServerModule = FHttpServerModule::Get();
	Router = HttpServerModule.GetHttpRouter(Port, true);
	if (!Router.IsValid())
	{
		UE_LOG(LogAIBlueprintMCPServer, Warning, TEXT("Unable to get HTTP router on port %u."), Port);
		return;
	}

	StatusRouteHandle = Router->BindRoute(
		FHttpPath(TEXT("/status")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(this, &FAIBlueprintMCPServer::HandleStatus));

	ToolRouteHandle = Router->BindRoute(
		FHttpPath(TEXT("/tool")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(this, &FAIBlueprintMCPServer::HandleTool));

	// Backward compatibility for early clients.
	LegacyStatusRouteHandle = Router->BindRoute(
		FHttpPath(TEXT("/aibp/status")),
		EHttpServerRequestVerbs::VERB_GET,
		FHttpRequestHandler::CreateRaw(this, &FAIBlueprintMCPServer::HandleStatus));

	LegacyToolRouteHandle = Router->BindRoute(
		FHttpPath(TEXT("/aibp/tool")),
		EHttpServerRequestVerbs::VERB_POST,
		FHttpRequestHandler::CreateRaw(this, &FAIBlueprintMCPServer::HandleTool));

	HttpServerModule.StartAllListeners();
	bStarted = true;
	UE_LOG(LogAIBlueprintMCPServer, Display, TEXT("AI Blueprint MCP listening on http://127.0.0.1:%u (routes: /status, /tool)"), Port);
}

void FAIBlueprintMCPServer::Stop()
{
	if (!bStarted)
	{
		return;
	}

	if (Router.IsValid())
	{
		if (StatusRouteHandle.IsValid())
		{
			Router->UnbindRoute(StatusRouteHandle);
		}
		if (ToolRouteHandle.IsValid())
		{
			Router->UnbindRoute(ToolRouteHandle);
		}
		if (LegacyStatusRouteHandle.IsValid())
		{
			Router->UnbindRoute(LegacyStatusRouteHandle);
		}
		if (LegacyToolRouteHandle.IsValid())
		{
			Router->UnbindRoute(LegacyToolRouteHandle);
		}
	}

	FHttpServerModule::Get().StopAllListeners();
	Router.Reset();
	bStarted = false;
}

bool FAIBlueprintMCPServer::HandleStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!IsAuthorized(Request))
	{
		CompleteJson(OnComplete, FAIBlueprintMCPJson::WriteResult(FAIBlueprintMCPResult::Failure(TEXT("Unauthorized."))), 401);
		return true;
	}

	CompleteJson(OnComplete, FAIBlueprintMCPJson::WriteJsonObject(FAIBlueprintMCPJson::MakeStatusObject()));
	return true;
}

bool FAIBlueprintMCPServer::HandleTool(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete)
{
	if (!IsAuthorized(Request))
	{
		CompleteJson(OnComplete, FAIBlueprintMCPJson::WriteResult(FAIBlueprintMCPResult::Failure(TEXT("Unauthorized."))), 401);
		return true;
	}

	const FString ContentType = HeaderValue(Request, TEXT("Content-Type"));
	if (!ContentType.IsEmpty() && !ContentType.Contains(TEXT("application/json"), ESearchCase::IgnoreCase))
	{
		CompleteJson(OnComplete, FAIBlueprintMCPJson::WriteResult(FAIBlueprintMCPResult::Failure(TEXT("Content-Type must be application/json."))), 415);
		return true;
	}

	if (Request.Body.Num() > MaxBodyBytes)
	{
		CompleteJson(OnComplete, FAIBlueprintMCPJson::WriteResult(FAIBlueprintMCPResult::Failure(TEXT("Request body is too large."))), 413);
		return true;
	}

	const FString Body = BodyToString(Request);

	TSharedPtr<FJsonObject> Root;
	FString Error;
	if (!FAIBlueprintMCPJson::ReadJsonObject(Body, Root, Error))
	{
		CompleteJson(OnComplete, FAIBlueprintMCPJson::WriteResult(FAIBlueprintMCPResult::Failure(Error)), 400);
		return true;
	}

	FString ToolName;
	if (!FAIBlueprintMCPJson::ReadString(Root, TEXT("tool"), ToolName, Error))
	{
		CompleteJson(OnComplete, FAIBlueprintMCPJson::WriteResult(FAIBlueprintMCPResult::Failure(Error)), 400);
		return true;
	}

	TSharedPtr<FJsonObject> Args;
	const TSharedPtr<FJsonObject>* ArgsObject = nullptr;
	if (!Root->TryGetObjectField(TEXT("args"), ArgsObject) || !ArgsObject || !ArgsObject->IsValid())
	{
		Args = MakeShared<FJsonObject>();
	}
	else
	{
		Args = *ArgsObject;
	}

	AsyncTask(ENamedThreads::GameThread, [OnComplete, ToolName, Args]()
	{
		const FAIBlueprintMCPResult Result = FAIBlueprintMCPBlueprintService::ExecuteTool(ToolName, Args);
		CompleteJson(OnComplete, FAIBlueprintMCPJson::WriteResult(Result), Result.bSuccess ? 200 : 400);
	});

	return true;
}

bool FAIBlueprintMCPServer::IsAuthorized(const FHttpServerRequest& Request) const
{
	if (bRequireLocalPeer && !IsLoopbackRequest(Request))
	{
		return false;
	}

	if (AuthToken.IsEmpty())
	{
		return true;
	}

	const FString HeaderToken = HeaderValue(Request, TEXT("X-AIBlueprintMCP-Token"));
	if (HeaderToken == AuthToken)
	{
		return true;
	}

	const FString BearerPrefix = TEXT("Bearer ");
	const FString AuthHeader = HeaderValue(Request, TEXT("Authorization"));
	return AuthHeader.StartsWith(BearerPrefix) && AuthHeader.RightChop(BearerPrefix.Len()) == AuthToken;
}

bool FAIBlueprintMCPServer::IsLoopbackRequest(const FHttpServerRequest& Request) const
{
	if (!Request.PeerAddress.IsValid())
	{
		return false;
	}

	const FString PeerAddress = Request.PeerAddress->ToString(false);
	return PeerAddress == TEXT("::1")
		|| PeerAddress == TEXT("0:0:0:0:0:0:0:1")
		|| PeerAddress.StartsWith(TEXT("127."));
}

void FAIBlueprintMCPServer::CompleteJson(const FHttpResultCallback& OnComplete, const FString& JsonText, int32 Code)
{
	TUniquePtr<FHttpServerResponse> Response = FHttpServerResponse::Create(JsonText, JsonMimeType);
	Response->Code = static_cast<EHttpServerResponseCodes>(Code);
	OnComplete(MoveTemp(Response));
}

FString FAIBlueprintMCPServer::BodyToString(const FHttpServerRequest& Request) const
{
	if (Request.Body.Num() == 0)
	{
		return FString();
	}

	const FUTF8ToTCHAR Converted(reinterpret_cast<const ANSICHAR*>(Request.Body.GetData()), Request.Body.Num());
	return FString(Converted.Length(), Converted.Get());
}

void FAIBlueprintMCPServer::LoadConfig()
{
	if (!GConfig)
	{
		return;
	}

	GConfig->GetBool(ConfigSection, TEXT("bAutoStartServer"), bAutoStart, GEditorPerProjectIni);

	int32 ConfigPort = static_cast<int32>(Port);
	if (GConfig->GetInt(ConfigSection, TEXT("Port"), ConfigPort, GEditorPerProjectIni) && ConfigPort > 0 && ConfigPort <= 65535)
	{
		Port = static_cast<uint32>(ConfigPort);
	}

	GConfig->GetString(ConfigSection, TEXT("AuthToken"), AuthToken, GEditorPerProjectIni);
	GConfig->GetBool(ConfigSection, TEXT("bRequireLocalPeer"), bRequireLocalPeer, GEditorPerProjectIni);
}
