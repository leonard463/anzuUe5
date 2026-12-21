#pragma once
#include "CoreMinimal.h"
#include "AnzuData.h"
#include "ProceduralMeshComponent.h"

class AAnzuDistrict;
class FAnzuRest;
struct FAnzuVending;

class FAnzuRig
{
public:
    void Initialize(UProceduralMeshComponent* Target,AAnzuDistrict* Map,const AnzuData::FObject& Scene);
    void Pose(FName Name,float Dt,bool bUniform,bool bShoeless,int32 Shot=0,float ShotTime=0.f,FAnzuVending* Vend=nullptr);

    void ClearStaleMotion();
    void ViewScale(float Distance,bool bOriginal)
    {
        bPlayLOD=!bOriginal && Distance>(bPlayLOD?102.f:125.f);
    }
    void Locomotion(FVector Velocity,float Heading,bool bFalling,float FlipTime,float Dt);
    bool Yielding=false;
    int32 HeelStrike() const { return Move.Strike; }
    void SetMood(int32 Number);
    void SetAnri(bool bEnable);

    void LookAt(bool bEnable,FVector CameraWorld);
    FTransform JointWorld(int32 Index) const;
    FVector Grip() const;
    FVector WaterBead(float RadiusAngle,int32 Cuff) const;
#if !UE_BUILD_SHIPPING
    int32 CheckSkirt(int32 Pass,int32 Frame) const;
    void ReviewDrape();
#endif
    float PrayerTime=-1.f;
    int32 Equipped=0,Carried=0;
    FTransform LeftGrip=FTransform::Identity;
    void ClimbOut(float Fraction) { Rim=Fraction; }
    void Throw(float Ready,float Windup,float Release=0.f);
    void Coin(float Seconds) { Toss=Seconds; }
    static FVector RiderHips(const FTransform& Ride);
    void Saddle(const FTransform& Support,float Board,float Dash);
    void React(int32 Zone,float Seconds) { Touch=Zone; TouchTime=Seconds; }

private:
    friend struct FAnzuVending;
    friend struct FAnzuDrive;
    const struct FAnzuDrive* Driver=nullptr;
    float DriveBlend=0.f;
    bool bDriverView=false;
    FVector2D ShoeRest=FVector2D::ZeroVector,ShoePressed=FVector2D::ZeroVector;
    void AtWheel();
    friend class FAnzuRest;
    FAnzuRest* Furniture=nullptr;
    FTransform PigBody=FTransform::Identity;
    float Mounted=0,Sprint=0;
    static constexpr int32 BackCols=35,BackRows=42;
    float HairLift[BackCols*BackRows]={};
    void SeparateHair(bool bUniform,float Dt,float Squat);
    void Straddle();
    void Rotate(int32 Id,FQuat4f Delta);
    void Bend(int32 Id,float Pitch,float Yaw=0.f);
    void Aim(int32 Id,int32 Tip,FVector3f Direction,float Weight);
    void Reach(int32 Id,int32 Middle,int32 Tip,FVector3f Target,FVector3f Pole,float Weight);
    void ActionsAfterSample(float Dt);
    void Blessing();
    void Clamber();
    void Footing(float Dt,bool bShoeless);
    void AirPose();
    void GroundPose(bool bStriding);
    void CrouchPose(bool bMoving,bool bWideSkirt);
    void RelaxHand(int32 Arm,FVector3f Along,FVector3f Palm,float Curl);
    void PairPose(int32 Shot,bool bShoeless);
    int32 ActiveShot=0;
    float LastBlush=0.f;
    void EasePose(FName Prior,float Dt);
    void Somersault();
    struct FStep
    {
        FVector Anchor=FVector::ZeroVector;
        bool bFixed=false;
    };
    struct FMovement
    {
        bool bReady=false,bAir=false,bPaused=false;
        float Speed=0,Vertical=0,Yaw=0,Turn=0,Drive=0,Brake=0;
        float Cycle=0,Run=0,Distance=118,Weight=0;
        float AirTime=0,Flip=-1,Tuck=0,LandingTime=1,Impact=0,Compression=0;
        FVector3f StrideAxis={-1.f,0.f,0.f};
        int32 Strike=INDEX_NONE;
        FStep Feet[2];
    } Move;
    float SwitchTime=0,SwitchLength=0;
    FVector3f LastGroove=FVector3f::ZeroVector,FromGroove=FVector3f::ZeroVector;
    FVector3f LastOrigin=FVector3f::ZeroVector,FromOrigin=FVector3f::ZeroVector;
    bool bHavePose=false;
    void Respond();
    void Launch();
    void CarryLeft(bool bFullSkirt);
    FVector3f CarryStart=FVector3f::ZeroVector,CarryEnd=FVector3f::ZeroVector;
    float CarryRadius=0.f;
    void Look(float Dt);
    FVector3f BodyPoint(FVector World) const;
    FName Expression=NAME_None;
    FVector Eye=FVector::ZeroVector;
    FQuat4f Gaze=FQuat4f::Identity;
    bool bGaze=false;
    float Rim=0,Hold=0,Swing=0,Toss=-1,TouchTime=0;
    int32 Touch=0;
    float BreezeTime=0;
    struct FWeavePoint
    {
        FVector3f Rest=FVector3f::ZeroVector,Target=FVector3f::ZeroVector,Goal=FVector3f::ZeroVector;
        FVector3f Position=FVector3f::ZeroVector,Velocity=FVector3f::ZeroVector,Start=FVector3f::ZeroVector;
        FVector3f Offset=FVector3f::ZeroVector,Turn=FVector3f::ZeroVector;
        AnzuData::FInfluence Skin{};
        int32 Bone=INDEX_NONE;
        float Mobility=0,Radius=0,Drag=0,Spring=0;
        bool bSleeve=false,bFitted=false;
        FVector3f Facing=FVector3f::ZeroVector;
    };
    struct FThread
    {
        int32 A,B;
        float Length,Compliance;
        float Lambda=0,Span=0;
    };
    struct FPanel
    {
        int32 First,Columns,Rows;
        int32 At(int32 Row,int32 Col) const
        {
            return First+FMath::Clamp(Row,0,Rows-1)*Columns+(Col+Columns)%Columns;
        }
    };
    struct FWeaveSample
    {
        int32 A=0,B=0,C=0,D=0;
        float U=0,V=0,Weight=0;
    };
    struct FDrape
    {
        TArray<FWeavePoint> Points;
        TArray<FThread> Threads;
        TArray<FPanel> Panels;
        FTransform Previous=FTransform::Identity;
        TArray<FVector3f> PreviousCaps;
        TArray<FIntVector3> Faces;
        TArray<FIntPoint> Pairs;
        TArray<int32> Links,Heads;
        float CollisionThickness=.43f,SelfRadius=.69f,EdgeStiffness=140000.f;
        bool bCCD=true,bReady=false;
        void Configure(int32 Suit);
        void BuildContacts(float R);
        void Separate(float R);
        void Join(int32 A,int32 B,float Compliance);
        void ProjectThreads(float InvH2,int32 Pass);
        void UpdateNormals();
        void Deform(const FWeaveSample& Sample,FVector3f& P,FVector3f& N) const;
    };
    FDrape Clothes[2],Hair,TwinHair;
    void Tailor();
    void Simulate(float Dt,bool bUniform);
    void Solve(FDrape& Net,float Dt,bool bHair,bool bUniform);
    float FloorDelta[2]={0.f,0.f};
    struct FJoint
    {
        int32 Parent;
        int32 Last=0;
        FVector3f Local,Rest;
        FQuat4f Rotation=FQuat4f::Identity;
        FQuat4f LastRotation=FQuat4f::Identity,FromRotation=FQuat4f::Identity;
        FVector3f Position=FVector3f::ZeroVector;
    };
    struct FTake
    {
        int32 Frames;
        float Seconds;
        float BodyPeriod=0.f;
        TArray<float> Values;
    };
    struct FUniformLink
    {
        int32 Piece,Vertex;
        float Recess;
    };
    struct FUniformPoint
    {
        TArray<int32,TInlineAllocator<8>> Adjacent;
        FVector3f Out=FVector3f::ZeroVector,Normal=FVector3f::ZeroVector;
        float Gap=0,Arm=0,Lift=0,Next=0;
        float Back=0,Shoulder=0,Side=0;
        bool bCollar=false;
        int32 Detail=0;
        int32 Vertex=0,Layer=-1,Begin=0,End=0;
    };
    struct FSleeveCloth;
    struct FUniformBinding
    {
        TSharedPtr<FSleeveCloth> Sleeves;
        struct FButton
        {
            FVector3f Center;
            FIntVector Face;
            FVector3f Barycentric;
        };
        TArray<FButton> Buttons;
        TArray<int32> Row;
        TArray<FUniformPoint> Points;
        TArray<FUniformLink> Links;
        TArray<FIntVector> BackFaces;
    };
    struct FPiece
    {
        AnzuData::FShape Shape;
        int32 Outfit,Tag;
        TArray<FVector> P,N;
        TArray<FWeaveSample> Weave;
        TSharedPtr<FUniformBinding> Uniform;
        TArray<int32> Rows,Triangles;
        TArray<int32> FullIndices;
        FVector2D Sole[2]={};
        TArray<int32> Correctives;
        float OfficeGap=.16f;
        bool bCompact=false,bAnriModel=false;
        uint64 LastFrame=MAX_uint64;
        int32 Original(int32 I) const { return bCompact?Rows[I]:I; }
    };
    void BindUniform(FPiece& Coat);
    void FitUniform(FPiece& Coat,float Dt);
    void BindDetails(FPiece& Coat);
    void DressFront(FPiece& Coat);
    void SeatUniformPanels(FPiece& Coat,int32 Layer);
    void PlaceAliceBow(FPiece& Bow);
    void BindSleeves(FPiece& Coat);
    void SolveSleeves(FPiece& Coat,float Dt);
    void BindSection(int32 Index,const TArray<int32>& Indices);
    void SmileLining(int32 Face,float Smile);
    void SubmitSection(int32 Index,const TArray<FColor>& Colors);
    TArray<FVector2D> MotionXY,HeightMotionZ;
    bool bPlayLOD=false;
    TWeakObjectPtr<UProceduralMeshComponent> Body;
    TArray<FPiece> Pieces;
    TArray<FJoint> Joints,TwinBones;
    static constexpr int32 FirstTailBone=300;
    bool bAnri=false;
    TMap<FName,FTake> Actions;
    FName State=NAME_None;
    float Time=0;
    int32 Stride=0;
    int32 Groove=2;
};
