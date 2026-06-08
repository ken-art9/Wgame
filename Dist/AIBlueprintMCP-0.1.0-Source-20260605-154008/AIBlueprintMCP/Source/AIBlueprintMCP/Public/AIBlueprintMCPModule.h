#pragma once

#include "CoreMinimal.h"
#include "Modules/ModuleManager.h"

class FAIBlueprintMCPServer;

class FAIBlueprintMCPModule : public IModuleInterface
{
public:
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;

private:
	TUniquePtr<FAIBlueprintMCPServer> Server;
};
