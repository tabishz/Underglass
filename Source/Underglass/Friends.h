#pragma once
#include "Living.h"
#include "Jelly.h"
#include "Friends.generated.h"
class UStaticMeshComponent; class UStaticMesh; class USphereComponent; class UBoxComponent; class UInstancedStaticMeshComponent; class UMaterialInstanceDynamic; class AUGProp;

/** A small body knocked flying: carries its momentum, tumbles, slides, lies on its back, rocks, and can be righted. */
struct FUGTumble
{
	FVector P=FVector::ZeroVector,V=FVector::ZeroVector,W=FVector::ZeroVector; FQuat Q=FQuat::Identity; bool On=false,Ground=false; float T=0,Down=0;
	void Start(const FVector& At,const FQuat& Rot,const FVector& Vel);
	/** Upright 0 = settle on its back, 1 = heave itself back onto its feet with Power. */
	void Step(const UWorld* Wd,const AActor* Me,const AActor* Skip,float Dt,float Radius,float Upright,float Power);
	float Up() const { return (float)Q.GetUpVector().Z; }
};

/** How a small animal was just treated. */
enum class EUGTouch : uint8 { None, Nudge, Ram, Land, Goo, Frost };

/** Bramblewick. A worn out bumblebee who becomes a friend for a drop, carries a small jelly and rides a big one. */
UCLASS() class UNDERGLASS_API AFriendBee : public AYield
{
	GENERATED_BODY()
public:
	AFriendBee(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override;
	/** flower, water, sunny spot, nap */
	UPROPERTY(EditAnywhere,BlueprintReadWrite) TArray<FVector> Spots;
	enum ES{Spent,Drink,Groom,Warm,Free,Carry,Strain,Ride,Tumbled,Squash,Gooed,Frozen,Rear};
	ES State() const{return S;} bool bFriend=false,bWarn=false; int32 Carries=0,Good=0,Clip=0,Tumbles=0,Jobs=0; float Rise=0,Along=0; EUGTouch Last=EUGTouch::None; int32 Job=0;
	void Setup(const FVector& At,bool bReady);
	float Ms=0;
	float HumLevel()const{return FMath::Max(Buzz,bFlying?.75f:0.f);} FVector Where()const{return Pos;} // for the ears
private:
	struct FLeg{FVector Foot=FVector::ZeroVector,From=FVector::ZeroVector,To=FVector::ZeroVector,V=FVector::ZeroVector;float K=1;};
	ES S=Spent; float T=0,Clock=0; TWeakObjectPtr<AJelly> J; FVector Pos=FVector::ZeroVector,Vel=FVector::ZeroVector; float Yaw=0,Roll=0,Pitch=0; FQuat Rot=FQuat::Identity; bool bGround=true,bFlying=false; float GroundZ=0;
	FUGTumble Tum; FLeg Leg[6]; FVector JV=FVector::ZeroVector,DropP=FVector::ZeroVector,DropFrom=FVector::ZeroVector; float DropK=-1,Tongue=0,Pollen=.15f,Wet=0,Ice=0,Flap=0,Buzz=0,Cool=0,GrabCool=0,Clench=0,Still=0,Nod=0,Look=0,LandT=9,Sore=0,JobT=0,HurtT=-99,SlamT=0,WarnT=0,Start=0,StartZ=0,Lift=0,ClipT=0,Spin=0,LastYawJ=0; FVector Prev=FVector::ZeroVector,CarryFrom=FVector::ZeroVector,Hold=FVector::ZeroVector; bool bJump=false,bNoted=false;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Part; UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Mids; UPROPERTY() TObjectPtr<USphereComponent> Ball; UPROPERTY() TObjectPtr<class USoundBase> Hum;
	UStaticMeshComponent* Mk(const TCHAR* Name,bool bShadow=true);
	void Go(ES N); void Sense(float Dt); void React(EUGTouch K,const FVector& V); void Think(float Dt); void Fly(float Dt,const FVector& To,float Speed,float Lag); void Move(const FVector& D,bool bCargo); void Routine(float Dt); void Carrying(float Dt); void Grab(); void Release(); void Pose(float Dt); void SetPartsT(int32 I,const FVector& P,const FQuat& Q,const FVector& S=FVector(1,1,1)); float Floor(const FVector& At,float Down=900) const; void Note(const TCHAR* Id,const TCHAR* Text);
public:
	virtual void Struck(const FVector& P,const FVector& V,float Speed,bool bFrost) override;
};

/** The crew: six you can tell apart, led by Nib and Dot, who never agree at corners. They work, sulk, help, and make themselves into a bridge. */
UCLASS() class UNDERGLASS_API AFriendAnts : public AYield
{
	GENERATED_BODY()
public:
	AFriendAnts(); virtual void BeginPlay() override; virtual void Tick(float Dt) override;
	UPROPERTY(EditAnywhere,BlueprintReadWrite) FVector Nest; UPROPERTY(EditAnywhere,BlueprintReadWrite) FVector Far; UPROPERTY(EditAnywhere,BlueprintReadWrite) FVector BridgeA; UPROPERTY(EditAnywhere,BlueprintReadWrite) FVector BridgeB;
	int32 Trust=0,Bridge=0,Kicks=0,Tumbles=0,Carried=0,Bowled=0; float Ms=0,Sag=0; EUGTouch Last=EUGTouch::None; bool bBlocked=false,bHelped=false;
	void Reset(int32 NewTrust); using Super::Reset;
	float CrumbDist()const;float TwigMoved()const{return Twig.IsValid()?FVector::Dist2D(Twig->GetActorLocation(),Block):-1.f;}
private:
	enum ES{Hide,Work,Tug,Argue,Lost,Greet,Scatter,Drum,Tumbled,Haul,Link,Fall,Gather,Climb,Flat,Gooed,Frozen,Return};
	struct FAnt{FVector P=FVector::ZeroVector,V=FVector::ZeroVector,To=FVector::ZeroVector;FQuat Q=FQuat::Identity;float Yaw=0,Size=1,T=0,Gait=0,Cool=0,Ph=0,Th=0,Ele=0;ES S=Hide;int32 Job=0,Named=-1,Slot=-1;FVector Feet[6];bool bFeet=false;FUGTumble Tum;};
	TArray<FAnt> A; TWeakObjectPtr<AJelly> J; FVector JV=FVector::ZeroVector; FVector Block=FVector::ZeroVector; float T=0,Clock=0,TwigTouched=-99,Strain=0,SagV=0,LoadS=.5f,KickCool=0,BridgeT=0,HurtT=-99,HaulCool=0; bool bBound=false; int32 Sound=0;
	TWeakObjectPtr<AUGProp> Twig,Haul_; TMap<TWeakObjectPtr<AUGProp>,FVector> Crumbs; FVector HaulAt=FVector::ZeroVector;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Isms; UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Mark; UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Plank; UPROPERTY() TArray<TObjectPtr<UBoxComponent>> Boxes;
	void Sense(float Dt); void One(int32 I,float Dt); bool Walk(FAnt& a,const FVector& To,float Speed,float Dt); void Draw(float Dt); FVector Ground(const FVector& At,float Up=60,float Down=200) const; FVector Span(float s,float Side) const; void BridgeTick(float Dt); void Trusted(int32 D,const TCHAR* Why); void Bowl(FAnt& a,const FVector& V); void Note(const TCHAR* Id,const TCHAR* Text);
public:
	virtual void Struck(const FVector& P,const FVector& V,float Speed,bool bFrost) override {}
};
