#pragma once

#include "CoreMinimal.h"
#include "HttpRouteHandle.h"
#include "HttpServerRequest.h"

class IHttpRouter;

class FAIBlueprintMCPServer
{
public:
	FAIBlueprintMCPServer();
	~FAIBlueprintMCPServer();

	void Start();
	void Stop();

private:
	bool HandleStatus(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool HandleTool(const FHttpServerRequest& Request, const FHttpResultCallback& OnComplete);
	bool IsAuthorized(const FHttpServerRequest& Request) const;
	bool IsLoopbackRequest(const FHttpServerRequest& Request) const;
	static void CompleteJson(const FHttpResultCallback& OnComplete, const FString& JsonText, int32 Code = 200);
	FString BodyToString(const FHttpServerRequest& Request) const;
	void LoadConfig();

	TSharedPtr<IHttpRouter> Router;
	FHttpRouteHandle StatusRouteHandle;
	FHttpRouteHandle ToolRouteHandle;
	FHttpRouteHandle LegacyStatusRouteHandle;
	FHttpRouteHandle LegacyToolRouteHandle;
	uint32 Port = 8765;
	FString AuthToken;
	bool bAutoStart = true;
	bool bRequireLocalPeer = true;
	bool bStarted = false;
};
