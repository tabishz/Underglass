#include "Beam.h"
#include "Jelly.h"
#include "Hold.h"
#include "Story.h"
#include "Foes.h"
#include "Critter.h"
#include "Small.h"
#include "Goo.h"
#include "Bot.h"
#include "Sound_.h"
#include "Underglass.h"
#include "EngineUtils.h"
#include "ProceduralMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"
#include "InputKeyEventArgs.h"

// Everything below is in uu from the frame's south-west floor corner (the actor). Rooms: 1 north-west, 2 north-east, 3 south-east, 4 south-west.
static const int32 LtNSeg=16,LtSides=16,LtRings=9,LtMo=260;
static const float LtTop=1000;
static UStaticMesh* LtMesh(const FString&N){auto*M=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Lanes/light/%s.%s"),*N,*N),nullptr,LOAD_NoWarn|LOAD_Quiet);if(!M)M=LoadObject<UStaticMesh>(nullptr,*FString::Printf(TEXT("/Game/Mesh/%s.%s"),*N,*N),nullptr,LOAD_NoWarn|LOAD_Quiet);if(!M)UE_LOG(LogUG,Warning,TEXT("light: no mesh %s"),*N);return M;}
static UMaterialInterface* LtMat(const TCHAR*N){return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Lanes/light/%s.%s"),N,N),nullptr,LOAD_NoWarn|LOAD_Quiet);}
static FLinearColor LtHue(uint8 M){return M==7?FLinearColor(1.f,.80f,.52f):FLinearColor(M&1?1.f:.04f,M&2?(M&1?.55f:.9f):.04f,M&4?1.f:.03f);}
static UStaticMeshComponent* LtMake(AActor*O,USceneComponent*Par,UStaticMesh*M,bool Solid)
{
	auto*C=NewObject<UStaticMeshComponent>(O);C->SetMobility(EComponentMobility::Movable);C->SetupAttachment(Par);C->SetStaticMesh(M);C->SetGenerateOverlapEvents(false);
	if(Solid){C->SetCollisionProfileName("BlockAll");C->SetCollisionResponseToChannel(ECC_GameTraceChannel1,ECR_Block);}else C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	C->RegisterComponent();return C;
}

// ------------------------------------------------------------ the shaving mirror
AMirrorStand::AMirrorStand(){PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostPhysics;Root=CreateDefaultSubobject<USceneComponent>("Root");RootComponent=Root;Root->SetMobility(EComponentMobility::Movable);}
void AMirrorStand::Set(float InNotch,float Pitch,float Height,float Start,float InLo,float InHi)
{
	Notch=InNotch;Turn=Start;Lo=InLo;Hi=InHi;
	if(!Stand){Stand=LtMake(this,Root,LtMesh(TEXT("SM_LT_MirrorStand")),true);Disc=LtMake(this,Root,LtMesh(TEXT("SM_LT_MirrorDisc")),true);Disc->ComponentTags={"Mirror"};}
	Disc->SetRelativeLocationAndRotation(FVector(0,0,Height),FRotator(Pitch,0,0));SetActorRotation(FRotator(0,Notch+Turn,0));
}
void AMirrorStand::Load(const FVector&P,const FVector&I,float Dt){const FVector r=P-GetActorLocation();Tq+=r.X*I.Y-r.Y*I.X;}
FVector AMirrorStand::SurfaceVelocity(const FVector&P)const{return FVector::CrossProduct(FVector(0,0,FMath::DegreesToRadians(W)),P-GetActorLocation());}
void AMirrorStand::Tick(float Dt)
{
	Super::Tick(Dt);Dt=FMath::Min(Dt,.033f);if(Tq==0&&FMath::Abs(W)<.05f&&(bNotched||FMath::Abs(Turn)>12))return;
	W+=Tq*.00115f;Tq=0;                                   // deg/s per unit of angular impulse: a rolling marble-sized jelly swings it, a brush nudges it
	W=FMath::Clamp(W,-110.f,110.f);
	// the notch in the clip: it takes a firm shove to leave, and it catches anything going slowly past
	if(FMath::Abs(Turn)<12){W+=(-Turn*45-W*13)*Dt;if(!bNotched&&FMath::Abs(Turn)<2.5f&&FMath::Abs(W)<40){bNotched=true;UGSound(this,TEXT("watch_tick"),GetActorLocation(),1,.6f);}}else bNotched=false;
	W*=FMath::Exp(-2.6f*Dt);const float Was=Turn;Turn+=W*Dt;
	if(Turn<Lo||Turn>Hi){Turn=FMath::Clamp(Turn,Lo,Hi);if(FMath::Abs(W)>15)UGSound(this,TEXT("thud_wood"),GetActorLocation(),FMath::Abs(W)/120,1.6f);W*=-.25f;}
	Click+=FMath::Abs(Turn-Was);if(Click>9){Click=0;UGSound(this,TEXT("watch_tick"),GetActorLocation(),.35f,1.5f);}
	SetActorRotation(FRotator(0,Notch+Turn,0));
}

// ------------------------------------------------------------ the beam
ABeam::ABeam(){PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostPhysics;RootComponent=CreateDefaultSubobject<USceneComponent>("Root");RootComponent->SetMobility(EComponentMobility::Movable);}
ABeam*ABeam::Get(const UWorld*W){for(TActorIterator<ABeam>It(W);It;++It)return *It;return nullptr;}
ABeam::FRecv*ABeam::Find(FName Id){for(auto&r:Recv)if(r.Id==Id)return &r;return nullptr;}
UStaticMeshComponent*ABeam::Mk(const TCHAR*Mesh,const FVector&P,const FRotator&R,float Scale,bool Solid)
{
	auto*C=LtMake(this,RootComponent,LtMesh(Mesh),Solid);C->SetWorldLocationAndRotation(P,R);C->SetWorldScale3D(FVector(Scale));Parts.Add(C);return C;
}
static void LtGem(TArray<TObjectPtr<UMaterialInstanceDynamic>>&G,UObject*O,UStaticMeshComponent*C,FName Slot,uint8 Mask)
{
	const int32 i=C->GetMaterialIndex(Slot);if(i<0)return;auto*M=UMaterialInstanceDynamic::Create(C->GetMaterial(i),O);M->SetVectorParameterValue("Tint",LtHue(Mask));C->SetMaterial(i,M);G.Add(M);
}
void ABeam::BeginPlay()
{
	Super::BeginPlay();
	for(TActorIterator<ADirectionalLight>It(GetWorld());It;++It){S=It->GetActorForwardVector();break;}
	if(S.Z>-.15f)S=FVector(.714,-.558,-.423);
	auto Hole=[&](FVector Coin,float Hz,uint8 Mask,bool Open){FHole h;h.P=At(Coin.X,Coin.Y,Coin.Z)-S*((Hz-Coin.Z)/-S.Z);h.Mask=Mask;h.Open=Open;Holes.Add(h);};
	auto R=[&](const TCHAR*Id,FVector P,float Rad,uint8 Need,bool Heat,float MinLens,bool Latch,float Dwell){FRecv r;r.Id=Id;r.P=P;r.R=Rad;r.Need=Need;r.Heat=Heat;r.MinLens=MinLens;r.Latch=Latch;r.Dwell=Dwell;Recv.Add(r);};
	Hole(FVector(720,2100,0),420,7,true);            // 0: room 1, across the only way in
	Hole(FVector(3000,1800,0),750,7,true);           // 1: room 2, onto the shaving mirror
	Holes.Add({At(1745,1378,LtTop),7,true,34});        // 2: room 3, down onto the drop of cut glass
	Hole(FVector(900,500,0),500,7,false);            // 3: room 4, behind the camera shutter
	Hole(FVector(546,224,0),300,7,false);            // 4: room 4, stopped with a cork (the other way)

	for(int i=0;i<Holes.Num();i++){const FVector d=i==2?(At(2420,850,600)-Holes[i].P).GetSafeNormal():S;auto*C=Mk(TEXT("SM_LT_Chink"),Holes[i].P+d*14,d.Rotation(),1,false);C->SetCastShadow(false);}

	// ---- room 1: a stub of candle holding a thread that holds the door
	const FVector Cn=At(1232,1699,0);Mk(TEXT("SM_LT_Candle"),Cn);Flame=Mk(TEXT("SM_LT_Flame"),Cn+FVector(0,0,108),FRotator::ZeroRotator,1,false);Flame->SetVisibility(false);Flame->SetCastShadow(false);
	Flicker=NewObject<UPointLightComponent>(this);Flicker->SetupAttachment(RootComponent);Flicker->SetIntensityUnits(ELightUnits::Candelas);Flicker->SetIntensity(0);Flicker->SetLightColor(FLinearColor(1.f,.52f,.18f));Flicker->SetAttenuationRadius(1100);Flicker->SetSourceRadius(9);Flicker->RegisterComponent();Flicker->SetWorldLocation(Cn+FVector(0,0,135));
	R(TEXT("candle"),Cn+FVector(0,0,80),100,0,true,0,true,.6f);
	Drop=Mk(TEXT("SM_LT_Drop"),At(1250,2120,110),FRotator::ZeroRotator,1,false);Prisms.Add(Drop->GetComponentLocation());   // a drop off a chandelier. It makes rainbows and solves nothing
	Filters.Add({At(380,1700,70),-FVector(S.X,S.Y,0).GetSafeNormal(),75,1});LtGem(Gems,this,Mk(TEXT("SM_LT_Wrapper"),At(380,1700,0),FRotator(0,FMath::RadiansToDegrees(FMath::Atan2(-S.Y,-S.X)),0),1,false),"gem",1);

	// ---- room 2: the mirror, the sun-bud and the leaves it grows
	const float Mh=400;const FVector H=Holes[1].P,Mp=H+S*((H.Z-At(0,0,Mh).Z)/-S.Z);
	const FVector2D Aim(FMath::Cos(FMath::DegreesToRadians(-120.f)),FMath::Sin(FMath::DegreesToRadians(-120.f)));const float Run=(Mh-90)/(-S.Z)*FVector2D(S.X,S.Y).Size();
	const FVector Bud(Mp.X+Aim.X*Run,Mp.Y+Aim.Y*Run,At(0,0,90).Z);const FVector Out=(Bud-Mp).GetSafeNormal(),Nm=(Out-S).GetSafeNormal();const FRotator Nr=Nm.Rotation();
	FActorSpawnParameters Sp;Mirror=GetWorld()->SpawnActor<AMirrorStand>(FVector(Mp.X,Mp.Y,At(0,0,0).Z),FRotator::ZeroRotator,Sp);Mirror->Tags={"LtMirror"};Mirror->Set(Nr.Yaw,Nr.Pitch,Mh,55,-14,75);
	Mk(TEXT("SM_LT_Bud"),FVector(Bud.X,Bud.Y,At(0,0,0).Z));R(TEXT("bud"),Bud,90,0,false,0,false,.35f);
	{   // the sleeping moth sits where the light goes when the mirror is only half turned
		const float a=FMath::DegreesToRadians(28.f);const FVector N2=Nm.RotateAngleAxis(28.f,FVector::UpVector);const FVector O2=S-2*FVector::DotProduct(S,N2)*N2;const FVector Mt=Mp+O2*((Mh-150)/FMath::Max(.1f,-O2.Z));
		auto*B=Mk(TEXT("SM_MO_Body"),Mt,FRotator(0,30,0),.9f,false);for(int s=0;s<2;s++){auto*Wg=Mk(s?TEXT("SM_MO_WingL"):TEXT("SM_MO_WingR"),Mt,FRotator(0,30,0),.9f,false);Wings.Add(Wg);}Wings.Add(B);
		R(TEXT("moth"),Mt,80,0,false,0,true,.3f);
	}
	const FVector Lp[3]={At(2600,1740,150),At(2330,1570,335),At(2050,1545,520)};
	for(int i=0;i<3;i++){auto*Lf=GetWorld()->SpawnActorDeferred<ALeaf>(ALeaf::StaticClass(),FTransform(FRotator(0,(i==0?-150.f:i==1?-100.f:-80.f),0),Lp[i]));Lf->Mesh->SetStaticMesh(LtMesh(TEXT("SM_LT_Pad")));Lf->FullScale=1;Lf->Grown=.05f;Lf->Stiff=2.6f;Lf->FinishSpawning(Lf->GetTransform());Leaves.Add(Lf->Mesh);Mk(TEXT("SM_LT_Stem"),FVector(Lp[i].X,Lp[i].Y,At(0,0,0).Z),FRotator::ZeroRotator,1,false)->SetWorldScale3D(FVector(1,1,(Lp[i].Z-At(0,0,0).Z)/100));}

	// ---- room 3: cut glass, three coloured eyes
	LtGem(Gems,this,Mk(TEXT("SM_LT_Prism"),At(2420,850,600),FRotator::ZeroRotator,1,false),"gem",7);Prisms.Add(At(2420,850,600));
	const float Yaw0=FMath::RadiansToDegrees(FMath::Atan2(S.Y,S.X));const float Cy[3]={32,0,-32};const float Ex[3]={105,115,105};
	for(int c=0;c<3;c++){const float y=Yaw0+Cy[c];const FVector d(FMath::Cos(FMath::DegreesToRadians(y))*.766,FMath::Sin(FMath::DegreesToRadians(y))*.766,-.643);const FVector Coin=At(2420,850,600)+d*(600/.643);
		const FVector E=Coin+FVector(d.X,d.Y,0).GetSafeNormal()*Ex[c];const FVector Eb(E.X,FMath::Max(E.Y,At(0,45,0).Y),At(0,0,0).Z);
		auto*C=Mk(TEXT("SM_LT_Eye"),Eb,FRotator(0,y+180,0));LtGem(Gems,this,C,"gem",1<<c);R(c==0?TEXT("eyer"):c==1?TEXT("eyeg"):TEXT("eyeb"),Eb+FVector(0,0,45),120,1<<c,true,0,true,.5f);}
	// ---- room 4: shutter, lever in a crack, the big seal
	const FVector Sh=Holes[3].P+S*80;const FRotator Sr=(-S).Rotation();Mk(TEXT("SM_LT_ShutterRing"),Sh,Sr,1,false);
	for(int i=0;i<6;i++){auto*B=Mk(TEXT("SM_LT_Blade"),Sh,Sr,1,false);Blades.Add(B);}
	Match=Mk(TEXT("SM_Match"),At(110,1110,150),FRotator(0,90,0),1.3f,false);Mk(TEXT("SM_LT_Crack"),At(0,1110,0));
	Stopper=Mk(TEXT("SM_Cork"),Holes[4].P+S*34-FVector(0,0,60),FRotator::ZeroRotator,1.1f,false);
	Seal=Mk(TEXT("SM_LT_Seal"),At(1450,130,0));R(TEXT("wax"),At(1450,130,85),125,0,true,84,true,1.2f);
	Mk(TEXT("SM_LT_Drip"),At(480,1240,0));
	// ---- doors: up and out of the way
	auto Dr=[&](FVector P,float Yw,FVector Scl,float Up){FDoor d;auto*C=Mk(TEXT("SM_LT_Door"),P,FRotator(0,Yw,0));C->SetWorldScale3D(Scl);d.C=C;d.Shut=P;d.Raise=P+FVector(0,0,Up);Doors.Add(d);};
	Dr(At(1700,2010,0),0,FVector(1,1,1),455);Dr(At(1700,710,0),0,FVector(1,1,1),455);Dr(At(525,0,0),90,FVector(1,1.07,1),460);
	// ---- runner bean: the way up to the terrace once the sun is in
	for(int i=0;i<16;i++){const float a=FMath::DegreesToRadians(90+120.f*i);const FVector P=At(550+200*FMath::Cos(a),-400+200*FMath::Sin(a),170*(i+1));auto*Lf=GetWorld()->SpawnActorDeferred<ALeaf>(ALeaf::StaticClass(),FTransform(FRotator(0,i%2?20:165,0),P));Lf->Mesh->SetStaticMesh(LtMesh(TEXT("SM_LT_Pad")));Lf->FullScale=.9f;Lf->Grown=.04f;Lf->Stiff=3.2f;Lf->FinishSpawning(Lf->GetTransform());Vine.Add(Lf->Mesh);}
	for(int i=0;i<16;i++){auto*C=Mk(TEXT("SM_LT_Stem"),At(550+((i%2)?-50:50),-400,170*i),FRotator((i%2?18:-18),0,0),1,false);C->SetWorldScale3D(FVector(1.5,1.5,1.85));C->SetVisibility(false);Vine.Add(C);}

	// ---- drawing
	Fx=NewObject<UProceduralMeshComponent>(this);Fx->SetupAttachment(RootComponent);Fx->SetUsingAbsoluteLocation(true);Fx->SetUsingAbsoluteRotation(true);Fx->SetCollisionEnabled(ECollisionEnabled::NoCollision);Fx->SetCastShadow(false);Fx->bAffectDistanceFieldLighting=false;Fx->RegisterComponent();Fx->SetWorldLocationAndRotation(FVector::ZeroVector,FQuat::Identity);
	Print=NewObject<UProceduralMeshComponent>(this);Print->SetupAttachment(RootComponent);Print->SetUsingAbsoluteLocation(true);Print->SetUsingAbsoluteRotation(true);Print->SetCollisionEnabled(ECollisionEnabled::NoCollision);Print->SetCastShadow(false);Print->RegisterComponent();Print->SetWorldLocationAndRotation(FVector::ZeroVector,FQuat::Identity);
	Mk(TEXT("SM_LT_Paper"),At(720,2100,0),FRotator(0,-38,0),1,false);
	auto Ism=[&](const TCHAR*Mesh,UMaterialInterface*M){auto*C=NewObject<UInstancedStaticMeshComponent>(this);C->SetupAttachment(RootComponent);C->SetUsingAbsoluteLocation(true);C->SetUsingAbsoluteRotation(true);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);C->SetStaticMesh(LtMesh(Mesh));if(M)C->SetMaterial(0,M);C->RegisterComponent();C->SetWorldLocationAndRotation(FVector::ZeroVector,FQuat::Identity);return C;};
	Motes=Ism(TEXT("SM_LT_Mote"),LtMat(TEXT("MI_LT_Mote")));{TArray<FTransform> T;T.Init(FTransform(FQuat::Identity,FVector::ZeroVector,FVector::ZeroVector),LtMo);Motes->AddInstances(T,false,true);}
	Flakes=Ism(TEXT("SM_LT_Chip"),nullptr);
	for(int i=0;i<6;i++){auto*L=NewObject<USpotLightComponent>(this);L->SetupAttachment(RootComponent);L->SetIntensityUnits(ELightUnits::Candelas);L->SetIntensity(0);L->SetAttenuationRadius(650);L->SetInnerConeAngle(9);L->SetOuterConeAngle(14);L->SetCastShadows(i==0);L->SetSourceRadius(2);L->RegisterComponent();Spots.Add(L);}
	for(const auto&h:Holes){auto*L=NewObject<UPointLightComponent>(this);L->SetupAttachment(RootComponent);L->SetIntensityUnits(ELightUnits::Candelas);L->SetIntensity(0);L->SetAttenuationRadius(900);L->SetCastShadows(false);L->SetLightColor(LtHue(7));L->RegisterComponent();L->SetWorldLocation(h.P+S*70);Bounce.Add(L);}
	for(int i=0;i<8;i++){auto*L=NewObject<UPointLightComponent>(this);L->SetupAttachment(RootComponent);L->SetIntensityUnits(ELightUnits::Candelas);L->SetIntensity(i%2?9:14);L->SetAttenuationRadius(1500);L->SetCastShadows(false);L->SetSourceRadius(120);L->SetLightColor(i%2?FLinearColor(.30f,.45f,.75f):FLinearColor(.85f,.55f,.30f));L->RegisterComponent();
		const float x[8]={450,1300,2100,3000,2200,3000,500,1200},y[8]={2450,1700,2450,1800,400,1100,500,1000};L->SetWorldLocation(At(x[i],y[i],i%2?620:330));}
	{FActorSpawnParameters Ts;auto*Br=GetWorld()->SpawnActor<ALtToy>(At(0,0,0),FRotator::ZeroRotator,Ts);Br->Bridge(At(870,2700,480),At(1340,2700,480));auto*Sw=GetWorld()->SpawnActor<ALtToy>(At(0,0,0),FRotator::ZeroRotator,Ts);Sw->Swing(At(2150,450,LtTop),780);}
	Mk(TEXT("SM_LT_Shelf"),At(0,0,0));
	{auto*L=NewObject<UPointLightComponent>(this);L->SetupAttachment(RootComponent);L->SetIntensityUnits(ELightUnits::Candelas);L->SetIntensity(3);L->SetLightColor(FLinearColor(1.f,.6f,.25f));L->SetAttenuationRadius(260);L->SetCastShadows(false);L->RegisterComponent();L->SetWorldLocation(At(1505,2720,492));}
	// fixed topology: LtNSeg cones and LtNSeg bright rings where light lands
	{TArray<FVector> V,N;TArray<int32> T;TArray<FVector2D> U;TArray<FLinearColor> C;
		for(int s=0;s<LtNSeg;s++){const int b=V.Num();for(int k=0;k<LtRings;k++)for(int i=0;i<=LtSides;i++){V.Add(FVector::ZeroVector);U.Add(FVector2D(i/(float)LtSides,k/(float)(LtRings-1)));}for(int k=0;k<LtRings-1;k++)for(int i=0;i<LtSides;i++){const int a=b+k*(LtSides+1)+i,c=a+LtSides+1;T.Append({a,c,a+1,a+1,c,c+1});}}
		for(int s=0;s<LtNSeg;s++){const int b=V.Num();for(int k=0;k<4;k++)for(int i=0;i<=LtSides;i++){V.Add(FVector::ZeroVector);U.Add(FVector2D(2+i/(float)LtSides,k/3.f));}for(int k=0;k<3;k++)for(int i=0;i<LtSides;i++){const int a=b+k*(LtSides+1)+i,c=a+LtSides+1;T.Append({a,c,a+1,a+1,c,c+1});}}
		N.Init(FVector::UpVector,V.Num());C.Init(FLinearColor(0,0,0,0),V.Num());Fx->CreateMeshSection_LinearColor(0,V,T,N,U,C,TArray<FProcMeshTangent>(),false);if(auto*M=LtMat(TEXT("M_LT_Beam")))Fx->SetMaterial(0,M);}
}
void ABeam::Door(int32 I){if(Doors.IsValidIndex(I)&&!Doors[I].Open){Doors[I].Open=true;UGSound(this,TEXT("thud_wood"),Doors[I].Shut,1,.7f);}}
// ------------------------------------------------------------ things that give underfoot
ALtToy::ALtToy(){PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.TickGroup=TG_PostPhysics;RootComponent=CreateDefaultSubobject<USceneComponent>("Root");RootComponent->SetMobility(EComponentMobility::Movable);}
void ALtToy::Bridge(const FVector&InA,const FVector&InB)
{
	A=InA;B=InB;const int n=FMath::RoundToInt((B-A).Size()/40);Z.Init(0,n);V.Init(0,n);
	for(int i=0;i<n;i++)Parts.Add(LtMake(this,RootComponent,LtMesh(TEXT("SM_LT_Slat")),true));Tick(.016f);
}
void ALtToy::Swing(const FVector&Pivot,float InLen)
{
	A=Pivot;Len=InLen;Parts.Add(LtMake(this,RootComponent,LtMesh(TEXT("SM_LT_Spool")),true));
	auto*Th=LtMake(this,RootComponent,LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cylinder.Cylinder")),false);if(auto*M=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Mat/MI_twine.MI_twine")))Th->SetMaterial(0,M);Parts.Add(Th);AV=FVector2D(.25f,.1f);
}
void ALtToy::Load(const FVector&P,const FVector&I,float Dt)
{
	if(Len>0){AV+=FVector2D(I.X,I.Y)*.00002f;return;}
	const int n=Z.Num();const float k=FVector::DotProduct(P-A,B-A)/(B-A).SizeSquared()*n-.5f;for(int i=0;i<n;i++){const float w=FMath::Max(0.f,1-FMath::Abs(i-k)/2.f);V[i]+=FMath::Min(0.f,(float)I.Z)*w*.0045f;}
}
FVector ALtToy::SurfaceVelocity(const FVector&P)const
{
	if(Len>0)return FVector(AV.X,AV.Y,0)*Len;
	const int n=Z.Num();const int i=FMath::Clamp((int)(FVector::DotProduct(P-A,B-A)/(B-A).SizeSquared()*n),0,n-1);return FVector(0,0,V[i]);
}
void ALtToy::Tick(float Dt)
{
	Super::Tick(Dt);Dt=FMath::Min(Dt,.033f);if(!Parts.Num())return;T+=Dt;
	if(Len>0)
	{
		AV+=(-Ang*(980/Len)-AV*.25f)*Dt;Ang+=AV*Dt;Ang=Ang.GetSafeNormal()*FMath::Min(.6f,(float)Ang.Size());
		const FVector P=A+FVector(FMath::Sin(Ang.X),FMath::Sin(Ang.Y),-FMath::Cos(Ang.X)*FMath::Cos(Ang.Y))*Len;const FVector U=(A-P).GetSafeNormal();
		Parts[0]->SetWorldLocationAndRotation(P,FRotationMatrix::MakeFromZ(U).Rotator());Parts[1]->SetWorldLocationAndRotation((A+P)/2,FRotationMatrix::MakeFromZ(U).Rotator());Parts[1]->SetWorldScale3D(FVector(.04,.04,(Len-55)/100));return;
	}
	const int n=Z.Num();for(int i=0;i<n;i++){const float l=i?Z[i-1]:0,r=i<n-1?Z[i+1]:0;V[i]+=((l+r-2*Z[i])*260-Z[i]*26-V[i]*5)*Dt;}
	const FRotator R=(B-A).Rotation();MaxSag=0;
	for(int i=0;i<n;i++){Z[i]=FMath::Clamp(Z[i]+V[i]*Dt,-140.f,30.f);MaxSag=FMath::Min(MaxSag,Z[i]);const float u=(i+.5f)/n;const float l=i?Z[i-1]:0,r=i<n-1?Z[i+1]:0;Parts[i]->SetWorldLocationAndRotation(FMath::Lerp(A,B,u)+FVector(0,0,Z[i]-26*FMath::Sin(u*PI)),FRotator(FMath::RadiansToDegrees(FMath::Atan2(r-l,80.f)),R.Yaw,0));}
}
void ABeam::Reset()
{
	for(auto&r:Recv){r.Charge=0;r.Lit=r.Done=false;}for(auto&d:Doors){d.Open=false;d.T=0;if(d.C.IsValid())d.C->SetWorldLocation(d.Shut);}
	bJam=bKnocked=bSun=bRead=false;Holes[3].Open=Holes[4].Open=false;StepL=0;VineT=0;WakeT=0;FlakeT=-1;Silly=0;Print->ClearAllMeshSections();Fl.Reset();Flakes->ClearInstances();
	Mirror->Set(Mirror->Notch,Mirror->Disc->GetRelativeRotation().Pitch,Mirror->Disc->GetRelativeLocation().Z,55,-14,75);Mirror->W=0;Mirror->bNotched=false;
	Flame->SetVisibility(false);Stopper->SetWorldLocation(Holes[4].P+S*34-FVector(0,0,60));Match->SetWorldLocationAndRotation(At(110,1110,150),FRotator(0,90,0));Seal->SetWorldScale3D(FVector(1));
	for(int i=0;i<Leaves.Num();i++)if(auto*L=Cast<ALeaf>(Leaves[i]->GetOwner())){L->GrowTo=L->Grown=.05f;L->SetActorScale3D(FVector(.05f));Leaves[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
	for(auto&V:Vine)if(auto*L=Cast<ALeaf>(V->GetOwner())){L->GrowTo=L->Grown=.04f;L->SetActorScale3D(FVector(.05f));V->SetVisibility(false);V->SetCollisionEnabled(ECollisionEnabled::NoCollision);}else V->SetVisibility(false);
	for(TActorIterator<AActor>It(GetWorld());It;++It)if(It->ActorHasTag("LtLid"))if(auto*C=It->FindComponentByClass<UStaticMeshComponent>())for(int i=0;i<C->GetNumMaterials();i++)C->SetMaterial(i,nullptr);
}

// ------------------------------------------------------------ tracing
void ABeam::Trace(float Dt)
{
	struct FRay{FVector O,D;float R,Half,Power,Reach,Lens;uint8 Mask;const void*From;};
	TArray<FRay,TInlineAllocator<24>> Q;
	for(int hi=0;hi<Holes.Num();hi++){const FHole&h=Holes[hi];const FVector d=hi==2?(Prisms[1]-h.P).GetSafeNormal():S;if(h.Open)Q.Add({h.P+d*24,d,h.Rad,0,1,3600,0,h.Mask,nullptr});}
	Segs.Reset();const float R=50*J->Size;const bool Flat=J->Melt>.5f,Frost=J->Essence==EEssence::Frost;
	uint8 Body=7;if(J->Essence==EEssence::Honey)Body=3;
	if(auto*Hl=AHold::Get(GetWorld()))for(auto&i:Hl->Items)if(i.C.IsValid()){const AActor*O=i.C->GetOwner();if(O->ActorHasTag("GelRed"))Body&=1;if(O->ActorHasTag("GelGreen"))Body&=2;if(O->ActorHasTag("GelBlue"))Body&=4;}
	FCollisionQueryParams Cq(SCENE_QUERY_STAT(Beam),true,J.Get());
	for(int qi=0;qi<Q.Num()&&Segs.Num()<LtNSeg;qi++)
	{
		const FRay r=Q[qi];FHitResult H;const bool Hit=GetWorld()->LineTraceSingleByChannel(H,r.O,r.O+r.D*r.Reach,ECC_Visibility,Cq);float L=Hit?H.Distance:r.Reach;
		int Ev=0;const void*Who=nullptr;float T=L;const FFilter*Fi=nullptr;FVector Pp;
		auto Near=[&](const FVector&C,float Rad,const void*Id,float&t){if(r.From==Id)return false;t=FVector::DotProduct(C-r.O,r.D);return t>0&&FVector::Dist(C,r.O+r.D*t)<Rad;};
		float t;if(!Flat&&Near(Lc,R+r.R*.6f,J.Get(),t)&&t<T){T=t;Ev=1;Who=J.Get();}
		for(const FVector&P:Prisms)if(Near(P,75,&P,t)&&t<T){T=t;Ev=2;Who=&P;Pp=P;}
		for(const FFilter&F:Filters){const float dn=FVector::DotProduct(r.D,F.N);if(r.From==&F||FMath::Abs(dn)<.05f)continue;t=FVector::DotProduct(F.P-r.O,F.N)/dn;if(t>0&&t<T&&FVector::Dist(r.O+r.D*t,F.P)<F.R){T=t;Ev=3;Who=&F;Fi=&F;}}
		const bool Mir=!Ev&&Hit&&((H.GetComponent()&&H.GetComponent()->ComponentHasTag("Mirror"))||(H.GetActor()&&H.GetActor()->ActorHasTag("Mirror")));
		FSeg s;s.A=r.O;s.B=r.O+r.D*T;s.R0=r.R;s.Half=r.Half;s.R1=r.R+T*FMath::Tan(r.Half);s.Reach=r.Reach;s.Power=r.Power;s.Lens=r.Lens;s.Mask=r.Mask;s.End=!Ev&&!Mir&&Hit;s.N=Hit?H.ImpactNormal:-r.D;Segs.Add(s);
		if(Mir){const FVector n=H.ImpactNormal;Q.Add({H.ImpactPoint+n*2,(r.D-2*FVector::DotProduct(r.D,n)*n).GetSafeNormal(),r.R,r.Half,r.Power*.92f,r.Reach-L,r.Lens,r.Mask,nullptr});}
		else if(Ev==1)
		{
			// a ball of water: rays bend toward the axis, so the beam follows the side of the body it strikes
			const uint8 m=r.Mask&Body;const float Reach=1400*FMath::Pow(J->Size,.9f);
			if(Frost)Q.Add({Lc,r.D,R,.7f,r.Power*.25f,500*J->Size,0,m,J.Get()});
			else if(m){const float f=3*R;FVector o=(r.O+r.D*FVector::DotProduct(Lc-r.O,r.D))-Lc;o=o.GetClampedToMaxSize(R);const FVector D=(r.D*f-o).GetSafeNormal();Q.Add({Lc+D*R*.9f,D,FMath::Min(28.f,R*.4f),FMath::DegreesToRadians(FMath::Max(11.f,r.Half*57.3f)),r.Power,Reach,R,m,J.Get()});}
		}
		else if(Ev==2)
		{
			const float y0=FMath::Atan2(r.D.Y,r.D.X);for(int c=0;c<3;c++){if(!(r.Mask&(1<<c)))continue;const float y=y0+FMath::DegreesToRadians(c==0?32.f:c==1?0.f:-32.f);const FVector D(FMath::Cos(y)*.766,FMath::Sin(y)*.766,-.643);Q.Add({Pp+D*20,D,22,FMath::DegreesToRadians(2.f),r.Power*.8f,1800,r.Lens,uint8(1<<c),Who});}
		}
		else if(Ev==3&&(r.Mask&Fi->Mask))Q.Add({s.B,r.D,r.R,r.Half,r.Power*.85f,r.Reach-T,r.Lens,uint8(r.Mask&Fi->Mask),Who});
	}
}
void ABeam::Receive(float Dt)
{
	const bool Glow=J->Essence==EEssence::Glow;FCollisionQueryParams Cq(SCENE_QUERY_STAT(BeamR),false,J.Get());
	for(const auto&c:Blades)Cq.AddIgnoredComponent(c.Get());
	for(auto&r:Recv)
	{
		bool On=false;
		for(const auto&s:Segs)
		{
			if(r.Need&&s.Mask!=r.Need)continue;if(r.Heat&&(s.Lens<=0||s.Power<.5f))continue;if(r.MinLens>0&&s.Lens<r.MinLens)continue;
			const FVector d=s.B-s.A;const float Len=d.Size();if(Len<1)continue;const FVector u=d/Len;const float t=FVector::DotProduct(r.P-s.A,u);
			const float Max=s.Half>.01f?s.Reach:Len+r.R*.5f;if(t<0||t>Max)continue;
			if(FVector::Dist(r.P,s.A+u*t)>r.R+s.R0+t*FMath::Tan(s.Half*1.4f))continue;
			FHitResult H;if(GetWorld()->LineTraceSingleByChannel(H,s.A,r.P,ECC_Visibility,Cq)&&H.Distance<FVector::Dist(s.A,r.P)-FMath::Max(95.f,r.R))continue;
			On=true;break;
		}
		if(!On&&Glow&&!r.Heat&&!r.Need&&FVector::Dist(Lc,r.P)<300*J->Size){FHitResult H;On=!GetWorld()->LineTraceSingleByChannel(H,Lc,r.P,ECC_Visibility,Cq)||H.Distance>FVector::Dist(Lc,r.P)-r.R;}
		r.Lit=On;r.Charge=FMath::Clamp(r.Charge+(On?Dt/r.Dwell:-Dt),0.f,1.f);
		if(r.Charge>=1&&!r.Done){r.Done=true;UGSound(this,TEXT("web_pluck"),r.P,1,1.5f);if(auto*G=AGoo::Get(GetWorld()))G->Dust(r.P,FVector::UpVector,120,8,14,FLinearColor(.9f,.75f,.45f));}
		if(!r.Latch&&r.Charge<=0)r.Done=false;
	}
}
void ABeam::Act(float Dt)
{
	const FVector C=J->Com();const float R=50*J->Size;Clock+=Dt;
	// room 1: the flame burns the thread and the door goes up
	if(auto*c=Find("candle")){if(c->Done){if(!Flame->IsVisible()){Flame->SetVisibility(true);UGSound(this,TEXT("thud_paper"),c->P,.8f,1.8f);}const float f=1+.14f*FMath::Sin(Clock*13)+.09f*FMath::Sin(Clock*29);Flame->SetWorldScale3D(FVector(1,1,f));Flicker->SetIntensity(60*f);if(c->Charge>0)Door(0);}else Flicker->SetIntensity(0);}
	// room 2: leaves come up while the bud is in the light, and sag back over six seconds
	const FRecv*Bud=Find("bud");const float Was=StepL;StepL=FMath::Clamp(StepL+(Bud&&Bud->Done&&Bud->Lit?Dt/1.2f:-Dt/6.f),0.f,1.f);
	if(StepL!=Was){for(int i=0;i<Leaves.Num();i++)if(auto*L=Cast<ALeaf>(Leaves[i]->GetOwner()))L->GrowTo=FMath::Max(.05f,FMath::Clamp(StepL*1.6f-i*.12f,0.f,1.f));}
	if(Was<=0&&StepL>0)UGSound(this,TEXT("leaf_brush"),Bud->P,1);
	// the moth wakes, opens, and takes the air for a while
	if(auto*m=Find("moth"))if(m->Done&&Wings.Num()==3){WakeT+=Dt;const float fly=FMath::SmoothStep(.8f,2.5f,WakeT);const FVector P=m->P+fly*FVector(150*FMath::Sin(WakeT*.9f),120*FMath::Cos(WakeT*1.3f),120+50*FMath::Sin(WakeT*2.1f));const float Fy=fly>0?WakeT*55:30;
		for(int i=0;i<3;i++)Wings[i]->SetWorldLocationAndRotation(P,FRotator(0,Fy,i==2?0.f:(i?1.f:-1.f)*FMath::Min(1.f,WakeT)*25*FMath::Sin(WakeT*(fly>0?26:3))));}
	// room 3: three eyes, each a ratchet
	{int n=0;for(const TCHAR*k:{TEXT("eyer"),TEXT("eyeg"),TEXT("eyeb")})if(auto*e=Find(k))n+=e->Done;if(n==3)Door(1);}
	// room 4: the shutter snaps at whatever bothers it; the lever in the crack lets the match drop into the blades
	const FVector Sh=Holes[3].P+S*80;const FRotator Sr=(-S).Rotation();
	if(!bJam&&ShutT<=0&&FVector::Dist(C,Sh)<R+170){ShutT=.45f;UGSound(this,TEXT("watch_tick"),Sh,1,.45f);}
	ShutT=FMath::Max(bJam?0.f:-.4f,ShutT-Dt);
	if(!bJam&&J->Size<.86f&&FVector::Dist2D(C,At(90,1110,0))<105&&C.Z<At(0,0,130).Z){bJam=true;UGSound(this,TEXT("domino"),At(90,1110,40),1,.8f);UGSound(this,TEXT("watch_tick"),Sh,1,.4f);}
	const float Want=bJam?.78f:ShutT>0?FMath::Sin(ShutT/.45f*PI):0;Holes[3].Open=bJam||Want>.5f;
	for(int i=0;i<Blades.Num();i++){const float a=i*60+Want*55;const FQuat q=Sr.Quaternion()*FQuat(FVector(1,0,0),FMath::DegreesToRadians(a));Blades[i]->SetWorldLocationAndRotation(Sh+q.RotateVector(FVector(i*.6f,0,0)),q*FQuat(FVector(1,0,0),FMath::DegreesToRadians(Want*30)));Blades[i]->SetWorldScale3D(FVector(1,1-Want*.55f,1-Want*.55f));}
	if(bJam){const FVector T=Sh+FVector(14,-10,-30);const FVector P=FMath::VInterpTo(Match->GetComponentLocation(),T,Dt,5);Match->SetWorldLocationAndRotation(P,FMath::RInterpTo(Match->GetComponentRotation(),FRotator(62,70,0),Dt,5));}
	// the stopper: hit it and it goes
	if(!bKnocked&&FVector::Dist2D(C,Stopper->Bounds.Origin)<R+90&&C.Z+R+40>Stopper->GetComponentLocation().Z){bKnocked=true;Holes[4].Open=true;UGSound(this,TEXT("cork_pop"),Stopper->Bounds.Origin,1);}
	if(bKnocked){const float g=At(0,0,8).Z;FVector P=Stopper->GetComponentLocation();if(P.Z>g){P+=FVector(120,0,-420)*Dt;P.Z=FMath::Max(g,(float)P.Z);Stopper->SetWorldLocationAndRotation(P,Stopper->GetComponentRotation()+FRotator(380*Dt,0,0));}}
	// the drip: stand under it and fill up
	const FVector Dp=At(480,1240,0);if(FVector::Dist2D(C,Dp)<60+R&&C.Z<Dp.Z+420){if(J->SizeGoal<2.4f){J->SizeGoal=FMath::Min(2.4f,J->SizeGoal+Dt*.22f);Drip-=Dt;if(Drip<0){Drip=.33f;UGSound(this,TEXT("drip"),C,.8f);if(auto*G=AGoo::Get(GetWorld()))G->Burst(C+FVector(0,0,R),FVector::UpVector,90,4,.4f,1.5f,FVector::ZeroVector);}}}
	else{Drip-=Dt;if(Drip<0){Drip=2.1f;UGSound(this,TEXT("drip"),Dp+FVector(0,0,400),.35f,.9f);if(auto*G=AGoo::Get(GetWorld()))G->Burst(Dp+FVector(0,0,520),FVector::DownVector,30,2,.8f,1.6f,FVector::ZeroVector);}}
	// the seal softens, lets the weight go, and the whole lid gives up its paint
	if(auto*w=Find("wax")){if(w->Charge>0&&!w->Done&&FMath::Frac(Clock*3)<Dt*3)if(auto*G=AGoo::Get(GetWorld()))G->Burst(w->P,FVector::DownVector,50,2,.6f,1.8f,FVector::ZeroVector);
		Seal->SetWorldScale3D(FVector(1+.25f*w->Charge,1+.25f*w->Charge,1-.7f*w->Charge));
		if(w->Done&&!bSun){bSun=true;FlakeT=0;Door(2);UGSound(this,TEXT("break_glass"),At(1700,1400,LtTop),.6f,.8f);
			for(TActorIterator<AActor>It(GetWorld());It;++It)if(It->ActorHasTag("LtLid"))if(auto*Cm=It->FindComponentByClass<UStaticMeshComponent>()){const int i=Cm->GetMaterialIndex("lt_paint");if(i>=0)if(auto*G=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Mat/MI_glassware.MI_glassware")))Cm->SetMaterial(i,G);}
			FRandomStream Rs(5);for(int i=0;i<520;i++){FFlake f;const float x=Rs.FRandRange(60,3340),y=Rs.FRandRange(60,2740);f.P=At(x,y,LtTop-20);f.V=FVector(0,0,-Rs.FRandRange(0,60));f.R=FRotator(Rs.FRandRange(-30,30),Rs.FRandRange(0,360),0);f.Wr=FRotator(Rs.FRandRange(-200,200),Rs.FRandRange(-90,90),Rs.FRandRange(-200,200));f.S=Rs.FRandRange(.3f,1.f);f.V.Y=Rs.FRandRange(-40,40);f.V.X=(x+y*.6f)/5000;Fl.Add(f);}
			TArray<FTransform> T;T.Init(FTransform(FQuat::Identity,At(0,0,LtTop),FVector(.001)),Fl.Num());Flakes->AddInstances(T,false,true);}}
	if(FlakeT>=0){FlakeT+=Dt;if(FlakeT<12){TArray<FTransform> T;const float g=At(0,0,3).Z;for(auto&f:Fl){if(FlakeT>f.V.X*3.f&&f.P.Z>g){f.V.Z=FMath::Max(f.V.Z-500*Dt,-170.f);f.P+=FVector(FMath::Sin(FlakeT*5+f.S*20)*60,f.V.Y,f.V.Z)*Dt;f.R+=f.Wr*Dt;if(f.P.Z<=g){f.P.Z=g;f.R.Pitch=f.R.Roll=0;}}T.Add(FTransform(f.R,f.P,FVector(f.S)));}Flakes->BatchUpdateInstancesTransforms(0,T,true,true,true);
			if(FlakeT<4&&FMath::FRand()<Dt*22)UGSound(this,TEXT("leaf_brush"),At(FMath::FRandRange(200.f,3200.f),FMath::FRandRange(200.f,2600.f),LtTop),.7f,FMath::FRandRange(1.5f,2.4f));}
		VineT=FMath::Min(1.f,VineT+Dt/6);for(int i=0;i<Vine.Num();i++){const float k=(i%16)/16.f;if(VineT<=k)continue;if(auto*L=Cast<ALeaf>(Vine[i]->GetOwner()))L->GrowTo=1;else Vine[i]->SetVisibility(true);}}
	// husks in the light burst like popcorn
	if(FMath::Frac(Clock*4)<Dt*4)for(TActorIterator<AUGProp>It(GetWorld());It;++It)if(It->ActorHasTag("Husk")&&It->Mesh->IsSimulatingPhysics()){const FVector P=It->GetActorLocation();for(const auto&s:Segs)if(FMath::PointDistToSegment(P,s.A,s.B)<60+s.R1*.5f){It->Mesh->AddImpulse(FVector(FMath::FRandRange(-200.f,200.f),FMath::FRandRange(-200.f,200.f),FMath::FRandRange(350.f,800.f)),NAME_None,true);It->Tags.Remove("Husk");UGSound(this,TEXT("cork_pop"),P,.5f,2.2f);if(auto*G=AGoo::Get(GetWorld()))G->Dust(P,FVector::UpVector,100,6,12,FLinearColor(.8f,.7f,.5f));break;}}
	for(auto&d:Doors)if(d.Open&&d.T<1&&d.C.IsValid()){d.T=FMath::Min(1.f,d.T+Dt/1.6f);const float k=d.T<.85f?FMath::InterpEaseInOut(0.f,1.03f,d.T/.85f,2.f):FMath::Lerp(1.03f,1.f,(d.T-.85f)/.15f);d.C->SetWorldLocation(FMath::Lerp(d.Shut,d.Raise,k));}
	// the chandelier drop swings on its thread
	{const FVector H=Prisms[0];const FVector d=C-H;if(d.Size()<R+45)DropV+=(d.Y>0?-1:1)*J->Vel().Size()*.003f+.4f*Dt;DropV+=(-DropA*14-DropV*.7f)*Dt;DropA+=DropV*Dt;const float a=FMath::Clamp(DropA,-.8f,.8f);Drop->SetWorldLocationAndRotation(H+FVector(0,FMath::Sin(a)*220,220*(1-FMath::Cos(a))),FRotator(0,Clock*11,FMath::RadiansToDegrees(a)));}
	Paper(Dt);
	for(const auto&G:Gems)if(G)G->SetScalarParameterValue("Lit",0);
	{int i=2;for(const TCHAR*k:{TEXT("eyer"),TEXT("eyeg"),TEXT("eyeb")}){if(Gems.IsValidIndex(i))if(auto*e=Find(k))Gems[i]->SetScalarParameterValue("Lit",e->Done?1.f:e->Charge);i++;}}
}
// the sheet of printing-out paper keeps your shadow, and prefers you silly
void ABeam::Paper(float Dt)
{
	if(Segs.Num()==0)return;const FVector Pp=At(720,2100,0);if(FVector::Dist2D(J->Com(),Pp)>190+50*J->Size||J->Com().Z>Pp.Z+500)return;
	float Rad[48]={0};FVector2D Mid(0,0);TArray<FVector2D> Q;Q.Reserve(J->Body.NS);for(int i=0;i<J->Body.NS;i++){const FVector p(J->Body.X[i].x,J->Body.X[i].y,J->Body.X[i].z);const FVector f=p+S*((p.Z-Pp.Z)/-S.Z);Q.Add(FVector2D(f));Mid+=FVector2D(f);}Mid/=Q.Num();
	for(auto&q:Q){const FVector2D d=q-Mid;const int k=(int)((FMath::Atan2(d.Y,d.X)+PI)/(2*PI)*47.999);Rad[k]=FMath::Max(Rad[k],(float)d.Size());}
	float lo=1e9,hi=0,av=0;for(int k=0;k<48;k++){if(Rad[k]<=0)Rad[k]=Rad[(k+47)%48];lo=FMath::Min(lo,Rad[k]);hi=FMath::Max(hi,Rad[k]);av+=Rad[k]/48;}
	const float Odd=(hi-lo)/FMath::Max(1.f,av);if(Odd<Silly+.08f)return;Silly=Odd;
	TArray<FVector> V,N;TArray<int32> T;V.Add(FVector(Mid,Pp.Z+7.5f));for(int k=0;k<48;k++){const float a=(k+.5f)/48*2*PI-PI;FVector2D q=Mid+FVector2D(FMath::Cos(a),FMath::Sin(a))*Rad[k];q.X=FMath::Clamp(q.X,Pp.X-150,Pp.X+150);q.Y=FMath::Clamp(q.Y,Pp.Y-150,Pp.Y+150);V.Add(FVector(q,Pp.Z+7.5f));}
	for(int k=0;k<48;k++)T.Append({0,1+(k+1)%48,1+k});N.Init(FVector::UpVector,V.Num());Print->CreateMeshSection_LinearColor(0,V,T,N,TArray<FVector2D>(),TArray<FLinearColor>(),TArray<FProcMeshTangent>(),false);if(auto*M=LtMat(TEXT("M_LT_Print")))Print->SetMaterial(0,M);
}
void ABeam::Draw(float Dt)
{
	TArray<FVector> V,N;TArray<FLinearColor> Col;const int Cn=LtNSeg*LtRings*(LtSides+1),Total=Cn+LtNSeg*4*(LtSides+1);V.Init(FVector::ZeroVector,Total);N.Init(FVector::UpVector,Total);Col.Init(FLinearColor(0,0,0,0),Total);
	int Spot=0;LitEnds=0;const FVector Cam=J->Cam->GetComponentLocation();
	for(int s=0;s<Segs.Num();s++)
	{
		const FSeg&g=Segs[s];const FVector d=g.B-g.A;const float L=d.Size();if(L<2)continue;const FVector u=d/L;FVector a,b;u.FindBestAxisVectors(a,b);const FLinearColor H=LtHue(g.Mask);
		const float K=g.Power*(g.Mask==7?1.f:1.35f);const float R1=FMath::Min(g.R1,g.R0+L*.2f);
		for(int k=0;k<LtRings;k++){const float f=k/(float)(LtRings-1);const float rr=FMath::Lerp(g.R0,R1,f);const FVector c=g.A+u*L*f;const float Fade=(g.Half>.01f?1-f*.55f:1.f)*(k==0?.25f:1.f);
			for(int i=0;i<=LtSides;i++){const float t=i*2*PI/LtSides;const FVector o=a*FMath::Cos(t)+b*FMath::Sin(t);const int v=s*LtRings*(LtSides+1)+k*(LtSides+1)+i;V[v]=c+o*rr;N[v]=o;Col[v]=FLinearColor(H.R,H.G,H.B,K*Fade);}}
		if(g.End){const FVector n=g.N;FVector p,q;n.FindBestAxisVectors(p,q);const float rr=FMath::Max(24.f,R1);
			// the coin it makes: an ellipse stretched along the slant, bright at the rim the way a lens throws it
			const float cs=FMath::Max(.3f,(float)FMath::Abs(FVector::DotProduct(u,n)));const FVector st=(u-n*FVector::DotProduct(u,n)).GetSafeNormal();const float Rf[4]={0,.72f,.93f,1.12f},Al[4]={.35f,.45f,1.f,0};
			for(int k=0;k<4;k++)for(int i=0;i<=LtSides;i++){const float t=i*2*PI/LtSides;FVector o=p*FMath::Cos(t)+q*FMath::Sin(t);o+=st*FVector::DotProduct(o,st)*(1/cs-1);const float w=1+.05f*FMath::Sin(t*5+Clock*2+s);const int v=Cn+s*4*(LtSides+1)+k*(LtSides+1)+i;V[v]=g.B+n*3+o*rr*Rf[k]*w;N[v]=n;Col[v]=FLinearColor(H.R,H.G,H.B,K*Al[k]);}
			if(Spot<Spots.Num()){LitEnds++;auto*Li=Spots[Spot++].Get();const float Back=FMath::Min(260.f,L);const float Ang=FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(rr*1.15f,Back)),6.f,40.f);Li->SetWorldLocationAndRotation(g.B-u*Back,u.Rotation());Li->SetOuterConeAngle(Ang);Li->SetInnerConeAngle(Ang*.6f);Li->SetLightColor(H);Li->SetIntensity(K*150*Back*Back/67600);}}
	}
	for(;Spot<Spots.Num();Spot++)Spots[Spot]->SetIntensity(0);
	if(!(Ticks&1))Fx->UpdateMeshSection_LinearColor(0,V,N,TArray<FVector2D>(),Col,TArray<FProcMeshTangent>());
	for(int i=0;i<Bounce.Num();i++)Bounce[i]->SetIntensity(Holes[i].Open?(bSun?0.f:28.f):0.f);
	// dust turning over in the light
	if((Ticks&1)&&Segs.Num()){TArray<FTransform> T;T.Reserve(LtMo);float Tot=0;for(auto&g:Segs)Tot+=FMath::Min(1600.f,(float)FVector::Dist(g.A,g.B));
		for(int i=0;i<LtMo;i++){float x=FMath::Frac(i*.6180339f)*Tot;int s=0;float L=0;for(;s<Segs.Num();s++){L=FMath::Min(1600.f,(float)FVector::Dist(Segs[s].A,Segs[s].B));if(x<=L||s==Segs.Num()-1)break;x-=L;}
			const FSeg&g=Segs[s];const FVector u=(g.B-g.A).GetSafeNormal();FVector a,b;u.FindBestAxisVectors(a,b);const float h=FMath::Frac(i*.7548776f),h2=FMath::Frac(i*.5698403f);const float f=FMath::Frac(x/FMath::Max(1.f,L)+Clock*(.006f+.01f*h));const float th=h*6.283f+Clock*(.12f+.2f*h2)*(i%2?1:-1);const float rr=FMath::Lerp(g.R0,g.R1,f)*FMath::Sqrt(h2)*(.9f+.15f*FMath::Sin(Clock*.7f+i));
			const FVector P=g.A+u*(f*L)+(a*FMath::Cos(th)+b*FMath::Sin(th))*rr;const float tw=FMath::Max(0.f,FMath::Sin(Clock*(.6f+h)+i*2.4f));const float Near=FMath::Clamp((float)(P-Cam).Size()/350-.3f,0.f,1.f);
			T.Add(FTransform(FQuat::Identity,P,FVector((.35f+h2*h2*.9f)*tw*Near*(g.Mask==7?1.f:.8f))));}
		Motes->BatchUpdateInstancesTransforms(0,T,true,true,true);}
}
void ABeam::WalkKeys(int Mask)
{
	auto*V=GEngine->GameViewport.Get();if(!V)return;const FKey K[5]={EKeys::W,EKeys::S,EKeys::A,EKeys::D,EKeys::R};
	for(int i=0;i<5;i++)if((Mask^Held)&(1<<i))V->InputKey(FInputKeyEventArgs(V->Viewport,FInputDeviceId::CreateFromInternalId(0),K[i],(Mask&(1<<i))?IE_Pressed:IE_Released,0ull));
	Held=Mask;
}
void ABeam::Walk(float Dt)
{
	// what a person does: a spider on you, stop and hold R
	for(TActorIterator<AFoeSpider>It(GetWorld());It;++It)if(It->St==AFoeSpider::Latched){WalkKeys(16);return;}
	// luring: keep the pipe between yourself and the beetle
	if(bLure){AActor*B=nullptr,*P=nullptr;for(TActorIterator<ABeetle>It(GetWorld());It;++It)B=*It;for(TActorIterator<AStandpipe>It(GetWorld());It;++It)P=*It;if(B&&P){const FVector2D p(P->GetActorLocation()),b(B->GetActorLocation());Goal=p+(p-b).GetSafeNormal()*430;}
		if(auto*Sy=AStory::Get(GetWorld()))if(Sy->Done[AStory::Pipe]){bLure=bWalk=false;bThere=true;WalkKeys(0);return;}}
	const FVector2D d=Goal-FVector2D(J->Com()),v(J->Vel().X,J->Vel().Y);WalkT-=Dt;
	bThere=!bLure&&d.Size()<20&&v.Size()<45;
	if(bThere||WalkT<0){bWalk=bLure=false;WalkKeys(0);if(!bThere)UE_LOG(LogUG,Warning,TEXT("light: walk gave up %.0f short at %s"),d.Size(),*(J->Com()-GetActorLocation()).ToCompactString());return;}
	const FVector2D e=(d*3.f).GetClampedToMaxSize(330)-v;const float y=FMath::DegreesToRadians(J->View.X);const float F=e.X*FMath::Cos(y)+e.Y*FMath::Sin(y),R=-e.X*FMath::Sin(y)+e.Y*FMath::Cos(y),M=FMath::Max3(FMath::Abs(F),FMath::Abs(R),70.f)*.45f;
	WalkKeys((F>M?1:0)|(F<-M?2:0)|(R<-M?4:0)|(R>M?8:0));
}
void ABeam::Tick(float Dt)
{
	Super::Tick(Dt);if(!J.IsValid()){J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(this,0));if(!J.IsValid()||J->Body.NV==0){J=nullptr;return;}Lc=J->Com();}
	if(bWalk)Walk(Dt);
	const bool Near=FVector::Dist2D(J->Com(),At(1700,1400,0))<5200||(J->bFree&&FVector::Dist2D(J->FreeP,At(1700,1400,0))<5200);
	if(Near!=Fx->IsVisible()){Fx->SetVisibility(Near);Motes->SetVisibility(Near);if(!Near){for(const auto&L:Spots)L->SetIntensity(0);for(const auto&L:Bounce)L->SetIntensity(0);Flicker->SetIntensity(0);}}
	if(!Near&&FlakeT<0)return;
	const double T0=FPlatformTime::Seconds();Dt=FMath::Min(Dt,.033f);
	// the eyes of the lens follow the body without its shiver
	Lc=FVector::Dist(Lc,J->Com())>400?J->Com():FMath::Lerp(Lc,J->Com(),1-FMath::Exp(-Dt/.08f));
	Trace(Dt);const double T1=FPlatformTime::Seconds();Receive(Dt);const double T2=FPlatformTime::Seconds();
	Ms=(T2-T0)*1000;MsMax=FMath::Max(MsMax*(Clock<3?0.f:1.f),(float)Ms);
	Act(Dt);Draw(Dt);
	const double All=(FPlatformTime::Seconds()-T0)*1000;TickSum+=All;Ticks++;
}

// ------------------------------------------------------------ readings and scene words for the bot (none of these solves anything)
static double LtRead(const UWorld*W,const TCHAR*Id,bool Done=true){auto*B=ABeam::Get(W);auto*r=B?B->Find(Id):nullptr;return r?(Done?r->Done:r->Lit):-1;}
#define LTREAD(V,N,E) static FBotRead V(TEXT(N),[](const UWorld*W)->double{auto*B=ABeam::Get(W);return B?(double)(E):-1;});
static FBotRead LtR0(TEXT("candle"),[](const UWorld*W){return LtRead(W,TEXT("candle"));});
static FBotRead LtR1(TEXT("nocandle"),[](const UWorld*W){return 1-LtRead(W,TEXT("candle"));});
static FBotRead LtR2(TEXT("bud"),[](const UWorld*W){return LtRead(W,TEXT("bud"),false);});
static FBotRead LtR3(TEXT("nobud"),[](const UWorld*W){return 1-LtRead(W,TEXT("bud"),false);});
static FBotRead LtR4(TEXT("eyer"),[](const UWorld*W){return LtRead(W,TEXT("eyer"));});
static FBotRead LtR5(TEXT("eyeg"),[](const UWorld*W){return LtRead(W,TEXT("eyeg"));});
static FBotRead LtR6(TEXT("eyeb"),[](const UWorld*W){return LtRead(W,TEXT("eyeb"));});
static FBotRead LtR7(TEXT("wax"),[](const UWorld*W){return LtRead(W,TEXT("wax"));});
static FBotRead LtR8(TEXT("nowax"),[](const UWorld*W){return 1-LtRead(W,TEXT("wax"));});
static FBotRead LtR9(TEXT("moth"),[](const UWorld*W){return LtRead(W,TEXT("moth"));});
LTREAD(LtR10,"noeyes",!(B->Find("eyer")->Done||B->Find("eyeg")->Done||B->Find("eyeb")->Done))
LTREAD(LtR11,"steps",B->StepL)
LTREAD(LtR12,"door1",B->Doors[0].T)
LTREAD(LtR13,"door2",B->Doors[1].T)
LTREAD(LtR14,"door3",B->Doors[2].T)
LTREAD(LtR15,"sunin",B->bSun)
LTREAD(LtR16,"jam",B->Holes[3].Open)
LTREAD(LtR17,"cork",B->Holes[4].Open)
LTREAD(LtR18,"beamcheap",B->MsMax<.2f)
LTREAD(LtR19,"litends",B->LitEnds)
static FBotWord LtW1(TEXT("ltreset"),[](UWorld*W,const TArray<FString>&){if(auto*B=ABeam::Get(W))B->Reset();});
static FBotWord LtW2(TEXT("ltlog"),[](UWorld*W,const TArray<FString>&){auto*B=ABeam::Get(W);auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(W,0));if(!B||!J)return;const FVector O=B->GetActorLocation();
	UE_LOG(LogUG,Display,TEXT("light: jelly %s size %.2f steps %.2f ms %.3f max %.3f"),*(J->Com()-O).ToCompactString(),J->Size,B->StepL,B->Ms,B->MsMax);UE_LOG(LogUG,Display,TEXT("light: whole tick average %.3f ms over %d frames"),B->Ticks?B->TickSum/B->Ticks:0.0,B->Ticks);
	for(auto&s:B->Segs)UE_LOG(LogUG,Display,TEXT("light: seg %s -> %s mask %d lens %.0f end %d on %s"),*(s.A-O).ToCompactString(),*(s.B-O).ToCompactString(),s.Mask,s.Lens,s.End,*[&](){FHitResult H;FCollisionQueryParams Q(SCENE_QUERY_STAT(BeamL),false,J);return W->LineTraceSingleByChannel(H,s.A,s.B+(s.B-s.A).GetSafeNormal()*4,ECC_Visibility,Q)&&H.GetComponent()?H.GetComponent()->GetName()+TEXT(" of ")+H.GetActor()->GetName():FString(TEXT("-"));}());
	for(auto&r:B->Recv)UE_LOG(LogUG,Display,TEXT("light: recv %s at %s lit %d done %d"),*r.Id.ToString(),*(r.P-O).ToCompactString(),r.Lit,r.Done);
	for(TActorIterator<AMirrorStand>It(W);It;++It)UE_LOG(LogUG,Display,TEXT("light: mirror turn %.1f notch %.1f at %s"),It->Turn,It->Notch,*(It->GetActorLocation()-O).ToCompactString());});
static FBotWord LtW4(TEXT("ltwalk"),[](UWorld*W,const TArray<FString>&A){auto*B=ABeam::Get(W);if(!B||A.Num()<2)return;const FVector O=B->GetActorLocation();B->Goal=FVector2D(O.X+FCString::Atof(*A[0]),O.Y+FCString::Atof(*A[1]));B->WalkT=A.Num()>2?FCString::Atof(*A[2]):8;B->bWalk=true;B->bLure=false;B->bThere=false;});
static FBotWord LtW5(TEXT("ltlure"),[](UWorld*W,const TArray<FString>&A){auto*B=ABeam::Get(W);if(!B)return;B->WalkT=A.Num()?FCString::Atof(*A[0]):60;B->bWalk=B->bLure=true;B->bThere=false;});
static FBotRead LtR21(TEXT("ltz"),[](const UWorld*W)->double{auto*B=ABeam::Get(W);auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(W,0));return B&&J?J->Com().Z-B->GetActorLocation().Z:-1;});
static FBotRead LtR20(TEXT("ltthere"),[](const UWorld*W)->double{auto*B=ABeam::Get(W);return B&&!B->bWalk?(B->bThere?1:0):-1;});
// put a slate in front of a hole (scene setup for the "a blocked beam does nothing" rows)
static FBotWord LtW3(TEXT("ltshade"),[](UWorld*W,const TArray<FString>&A){auto*B=ABeam::Get(W);if(!B)return;static TArray<TWeakObjectPtr<AActor>> Made;for(auto&a:Made)if(a.IsValid())a->Destroy();Made.Reset();
	for(const FString&k:A){const int i=FCString::Atoi(*k);if(!B->Holes.IsValidIndex(i))continue;const FVector D=i==2?(FVector(2420,850,600)-FVector(1745,1378,1000)).GetSafeNormal():FVector(.714,-.558,-.423);
		auto*Ac=W->SpawnActor<AActor>();auto*C=NewObject<UStaticMeshComponent>(Ac);Ac->SetRootComponent(C);C->SetMobility(EComponentMobility::Movable);C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));C->SetCollisionProfileName("BlockAll");C->RegisterComponent();C->SetWorldLocationAndRotation(B->Holes[i].P+D*110,D.Rotation());C->SetWorldScale3D(FVector(.1,1.6,1.6));Made.Add(Ac);}});
// test player: look at goal n, a little up, as a person lining up a shot would
static FBotWord LtW9(TEXT("facegoal"),[](UWorld*W,const TArray<FString>&A){auto*S=AStory::Get(W);auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(W,0));if(!S||!J||!A.Num())return;const int n=FCString::Atoi(*A[0]);for(auto&g:S->Goals())if(g.Id==n)J->View=FVector2D((g.At-J->Com()).Rotation().Yaw,A.Num()>1?FCString::Atof(*A[1]):-14);});
