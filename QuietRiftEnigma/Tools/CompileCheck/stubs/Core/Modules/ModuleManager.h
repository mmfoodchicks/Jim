#pragma once
#include "CoreMinimal.h"
#include "Modules/ModuleInterface.h"
class FModuleManager { public: static FModuleManager& Get(); IModuleInterface* LoadModule(const FName InModuleName, uint32 Flags = 0); bool IsModuleLoaded(const FName InModuleName) const; IModuleInterface* GetModule(const FName InModuleName); bool ModuleExists(const TCHAR* ModuleName, FString* OutModuleFilePath = nullptr) const; template<typename T> static T& LoadModuleChecked(const FName InModuleName); template<typename T> static T* LoadModulePtr(const FName InModuleName); template<typename T> static T& GetModuleChecked(const FName ModuleName); template<typename T> static T* GetModulePtr(const FName ModuleName); };
class FDefaultModuleImpl : public IModuleInterface {}; class FDefaultGameModuleImpl : public FDefaultModuleImpl { public: virtual bool IsGameModule() const override { return true; } };
#define IMPLEMENT_MODULE(ModuleImplClass, ModuleName) extern "C" UE_STUB_EXPORT IModuleInterface* InitializeModule_##ModuleName(); IModuleInterface* InitializeModule_##ModuleName() { return new ModuleImplClass(); }
#define IMPLEMENT_GAME_MODULE(ModuleImplClass, ModuleName) IMPLEMENT_MODULE(ModuleImplClass, ModuleName)
#define IMPLEMENT_PRIMARY_GAME_MODULE(ModuleImplClass, ModuleName, DEPRECATED_GameName) IMPLEMENT_GAME_MODULE(ModuleImplClass, ModuleName)
