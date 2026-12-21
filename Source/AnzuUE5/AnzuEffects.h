#pragma once
#include "CoreMinimal.h"
#include "AnzuGear.h"
class UStaticMeshComponent;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;
class FAnzuEffects
{
public:
    AnzuGear::FKit Kit;
    UStaticMeshComponent *Beret=nullptr,*Coin=nullptr;
    UProceduralMeshComponent *Paper=nullptr,*Petals=nullptr;
    UMaterialInstanceDynamic* Emulsion=nullptr;
    TArray<UStaticMeshComponent*> Birds;
    FVector Blossom=FVector::ZeroVector,Palm=FVector::ZeroVector,Target=FVector::ZeroVector,Toss=FVector::ZeroVector,Splash=FVector::ZeroVector,Origin=FVector::ZeroVector,Across=FVector::ZeroVector;
    float Hold=0,Swing=-1,Travel=0,Change=-1,Card=-1,Plume=-1,Gulls=-1,Stars=-1;
    bool bBook=false,bRelease=false,bCoinFree=false,bFortune=false,bReady=false;
    int32 Goal=0,Image=0,Last=-1;
};
