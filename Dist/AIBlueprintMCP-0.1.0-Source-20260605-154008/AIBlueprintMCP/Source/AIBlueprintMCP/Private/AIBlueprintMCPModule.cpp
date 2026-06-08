#include "AIBlueprintMCPModule.h"

#include "AIBlueprintMCPServer.h"

#define LOCTEXT_NAMESPACE "FAIBlueprintMCPModule"

void FAIBlueprintMCPModule::StartupModule()
{
	Server = MakeUnique<FAIBlueprintMCPServer>();
	Server->Start();
}

void FAIBlueprintMCPModule::ShutdownModule()
{
	if (Server.IsValid())
	{
		Server->Stop();
		Server.Reset();
	}
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FAIBlueprintMCPModule, AIBlueprintMCP)
