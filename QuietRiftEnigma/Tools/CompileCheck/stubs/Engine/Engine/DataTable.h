#pragma once
#include "CoreMinimal.h"
#include "UObject/ObjectMacros.h"
#include "UObject/Object.h"
#include "UObject/Class.h"
#include "Templates/SubclassOf.h"
class UDataTable; class UAssetImportData; class FDataValidationContext;
DECLARE_MULTICAST_DELEGATE(FOnDataTableChanged)
struct FTableRowBase { UE_STUB_STRUCT(FTableRowBase) FTableRowBase(); virtual ~FTableRowBase(); FTableRowBase(const FTableRowBase&); FTableRowBase& operator=(const FTableRowBase&); virtual void OnPostDataImport(const UDataTable* InDataTable, const FName InRowName, TArray<FString>& OutCollectedImportProblems); virtual void OnDataTableChanged(const UDataTable* InDataTable, const FName InRowName);
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const;
#endif
};
enum class EDataTableExportFlags : uint8 { None = 0, UsePrettyPropertyNames = 1 << 0, UsePrettyEnumNames = 1 << 1, UseJsonObjectsForStructs = 1 << 2, UseSimpleText = 1 << 3 }; ENUM_CLASS_FLAGS(EDataTableExportFlags)
class UDataTable : public UObject
{
	UE_STUB_CLASS(UDataTable, UObject) UDataTable(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());
	friend class UCompositeDataTable; friend struct FDataTableEditorUtils;
	UPROPERTY() TObjectPtr<UScriptStruct> RowStruct; UPROPERTY() uint8 bStripFromClientBuilds:1; UPROPERTY() uint8 bIgnoreExtraFields:1; UPROPERTY() uint8 bIgnoreMissingFields:1; UPROPERTY() uint8 bPreserveExistingValues:1; UPROPERTY() FString ImportKeyField;
#if WITH_EDITORONLY_DATA
	UPROPERTY() TObjectPtr<class UAssetImportData> AssetImportData; UPROPERTY() FTopLevelAssetPath RowStructPathName;
#endif
protected:
	TMap<FName, uint8*> RowMap; virtual void AddRowInternal(FName RowName, uint8* RowDataPtr); virtual void RemoveRowInternal(FName RowName); UScriptStruct& GetEmptyUsingStruct() const; virtual TMap<FName, uint8*>& GetNonConstRowMap() const;
private:
	FOnDataTableChanged OnDataTableChangedDelegate;
public:
	virtual void FinishDestroy() override; virtual void PostInitProperties() override; virtual void PostLoad() override; virtual bool NeedsLoadForClient() const override; static void AddReferencedObjects(UObject* InThis, FReferenceCollector& Collector);
	virtual const TMap<FName, uint8*>& GetRowMap() const; const UScriptStruct* GetRowStruct() const; FTopLevelAssetPath GetRowStructPathName() const; virtual bool AllowDuplicateRowsOnImport() const; FOnDataTableChanged& OnDataTableChanged(); void HandleDataTableChanged(FName ChangedRowName = NAME_None); TArray<FName> GetRowNames() const; uint8* FindRowUnchecked(FName RowName) const; virtual void EmptyTable(); virtual void RemoveRow(FName RowName); virtual void AddRow(FName RowName, const FTableRowBase& RowData); virtual void AddRow(FName RowName, const uint8* RowData, const UScriptStruct* RowType); FProperty* FindTableProperty(const FName& PropertyName) const; bool CopyImportOptions(UDataTable* SourceTable);
	template<class T> void GetAllRows(const TCHAR* ContextString, TArray<T*>& OutRowArray) const; template<class T> void GetAllRows(const FString& ContextString, TArray<T*>& OutRowArray) const;
	template<class T> T* FindRow(FName RowName, const TCHAR* ContextString, bool bWarnIfRowMissing = true) const { static_assert(std::is_base_of_v<FTableRowBase, T>, "FindRow needs an FTableRowBase"); return nullptr; } template<class T> T* FindRow(FName RowName, const FString& ContextString, bool bWarnIfRowMissing = true) const { static_assert(std::is_base_of_v<FTableRowBase, T>, "FindRow needs an FTableRowBase"); return nullptr; }
	template<class T> void ForeachRow(const TCHAR* ContextString, TFunctionRef<void(const FName& Key, const T& Value)> Predicate) const; template<class T> void ForeachRow(const FString& ContextString, TFunctionRef<void(const FName& Key, const T& Value)> Predicate) const;
	TArray<FString> CreateTableFromCSVString(const FString& InString); TArray<FString> CreateTableFromJSONString(const FString& InString);
#if WITH_EDITOR
	virtual void CleanBeforeStructChange(); virtual void RestoreAfterStructChange(); FString GetTableAsString(const EDataTableExportFlags InDTExportFlags = EDataTableExportFlags::None) const; FString GetTableAsCSV(const EDataTableExportFlags InDTExportFlags = EDataTableExportFlags::None) const; FString GetTableAsJSON(const EDataTableExportFlags InDTExportFlags = EDataTableExportFlags::None) const; TArray<FString> CreateTableFromOtherTable(const UDataTable* InTable); TArray<FString> CreateTableFromRawData(TMap<FName, const uint8*>& DataMap, UScriptStruct* InRowStruct); TArray<FString> GetColumnTitles() const; TArray<FString> GetUniqueColumnTitles() const; TArray<TArray<FString>> GetTableData(const EDataTableExportFlags InDTExportFlags = EDataTableExportFlags::None) const; virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif
};
struct FDataTableRowHandle
{
	UE_STUB_STRUCT(FDataTableRowHandle) FDataTableRowHandle(); UPROPERTY() TObjectPtr<const UDataTable> DataTable; UPROPERTY() FName RowName; bool IsNull() const; FString ToDebugString(bool bUseFullPath = false) const; bool operator==(FDataTableRowHandle const& Other) const; bool operator!=(FDataTableRowHandle const& Other) const;
	template<class T> T* GetRow(const TCHAR* ContextString) const; template<class T> T* GetRow(const FString& ContextString) const;
};
struct FDataTableCategoryHandle { UE_STUB_STRUCT(FDataTableCategoryHandle) UPROPERTY() TObjectPtr<const class UDataTable> DataTable; UPROPERTY() FName ColumnName; UPROPERTY() FName RowContents; bool IsNull() const; template<class T> void GetRows(TArray<T*>& OutRows, const FString& ContextString) const; bool operator==(FDataTableCategoryHandle const& Other) const; bool operator!=(FDataTableCategoryHandle const& Other) const; };
