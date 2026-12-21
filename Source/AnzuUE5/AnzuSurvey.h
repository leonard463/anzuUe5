#pragma once

#include "CoreMinimal.h"

class AAnzuDistrict;
class FJsonObject;

namespace AnzuSurvey
{
    struct FFrontage
    {
        FVector Start,End,Facing;
        int32 Courses;
        bool bEnd,bMailbox,bPave;
    };

    void RainChannels(AAnzuDistrict* Map,const FVector& A,const FVector& B);
    void Cedars(AAnzuDistrict* Map,const TArray<FVector>& Roots);
    void Frontages(AAnzuDistrict* Map,const TArray<FFrontage>& Walls);
    void Dress(AAnzuDistrict* Map,const TSharedPtr<FJsonObject>& Scene);
}
