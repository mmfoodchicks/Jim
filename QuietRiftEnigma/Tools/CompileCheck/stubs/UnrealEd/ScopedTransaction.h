#pragma once
#include "CoreMinimal.h"
class UObject;
class FScopedTransaction
{
public:
	FScopedTransaction(const FText& SessionName, const bool bShouldActuallyTransact = true); FScopedTransaction(const TCHAR* TransactionContext, const FText& SessionName, UObject* PrimaryObject, const bool bShouldActuallyTransact = true); ~FScopedTransaction();
	void Cancel(); bool IsOutstanding() const;
protected:
	int32 Index;
private:
	UE_NONCOPYABLE(FScopedTransaction);
};
