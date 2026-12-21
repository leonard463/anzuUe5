#pragma once

#include "CoreMinimal.h"

class AAnzuDistrict;
class FJsonObject;

namespace AnzuHedges
{
    void Gardens(AAnzuDistrict* Map,const TArray<FTransform>& Plants,bool bLoose=false);
    void Dress(AAnzuDistrict* Map,const TSharedPtr<FJsonObject>& Scene);
}
