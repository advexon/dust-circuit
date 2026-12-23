#pragma once
#include "CoreMinimal.h"

// One table drives the option pages, keyboard and controller focus, and clicks.
struct FCircuitOption
{
    FName Id;
    const TCHAR* Caption;
    const TCHAR* Help;
    int32 Page;
};

namespace CircuitOptions
{
enum EPage : int32 { Video, Audio, Driving, Controls, PageCount };
const TCHAR* PageName(int32 Page);
const TArray<FCircuitOption>& Rows();
}
