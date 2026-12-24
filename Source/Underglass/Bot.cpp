#include "Bot.h"
#if !PLATFORM_WINDOWS
#define _popen popen
#define _pclose pclose
#endif
#include "UGHud.h"
#include "Engine/OverlapResult.h"
#include "Jelly.h"
#include "Goo.h"
#include "Story.h"
#include "Critter.h"
#include "EngineUtils.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "Underglass.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "UnrealClient.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "ShaderCompiler.h"
#include "Materials/MaterialInstanceDynamic.h"
#include <stdio.h>
TMap<FString,TFunction<void(UWorld*,const TArray<FString>&)>>& UBot::Words(){static TMap<FString,TFunction<void(UWorld*,const TArray<FString>&)>> M;return M;}
TMap<FString,TFunction<double(const UWorld*)>>& UBot::Reads(){static TMap<FString,TFunction<double(const UWorld*)>> M;return M;}
bool UBot::Saves=false;int32 UBot::Keep=0,UBot::KeepF=0,UBot::KeepP=0;
bool UBot::Active(){FString F;return FParse::Value(FCommandLine::Get(),TEXT("-UGBot="),F)&&!F.IsEmpty();}
bool UBot::ShouldCreateSubsystem(UObject*O) const{const UWorld*W=Cast<UWorld>(O);return Active()&&W&&W->IsGameWorld()&&Super::ShouldCreateSubsystem(O);}
void UBot::OnWorldBeginPlay(UWorld&W)
{
	Super::OnWorldBeginPlay(W);FString F;FParse::Value(FCommandLine::Get(),TEXT("-UGBot="),F);TArray<FString> L;if(!FFileHelper::LoadFileToStringArray(L,*F)){UE_LOG(LogUG,Error,TEXT("bot script missing %s"),*F);return;}
	Out=FPaths::ProjectSavedDir()/TEXT("UG")/FPaths::GetBaseFilename(F);IFileManager::Get().MakeDirectory(*Out,true);for(FString&s:L){int32 c;if(s.FindChar('#',c))s.LeftInline(c);TArray<FString> P;s.ParseIntoArrayWS(P);if(P.Num()){FLine l;l.C=P[0];P.RemoveAt(0);l.A=P;Lines.Add(l);}}
	Csv.Add(TEXT("t,mark,x,y,z,vx,vy,vz,h,touch,anch,vol,stretch,omega,nz,solve,contact,skin,frame"));H=UGameViewportClient::OnScreenshotCaptured().AddUObject(this,&UBot::OnShot);At=Keep;Fails=KeepF;Passes=KeepP;UE_LOG(LogUG,Display,TEXT("bot: %d lines from %s, starting at %d"),Lines.Num(),*F,At);
}
void UBot::Key(FKey K,bool D){if(D)Down.Add(K);else Down.Remove(K);auto*V=GEngine->GameViewport.Get();if(V)V->InputKey(FInputKeyEventArgs(V->Viewport,FInputDeviceId::CreateFromInternalId(0),K,D?IE_Pressed:IE_Released,0ull));}
void UBot::Mouse(double X,double Y){auto*V=GEngine->GameViewport.Get();if(!V)return;const float d=GetWorld()->GetDeltaSeconds();V->InputAxis(FInputKeyEventArgs(V->Viewport,FInputDeviceId::CreateFromInternalId(0),EKeys::MouseX,(float)X,d,1,0ull));V->InputAxis(FInputKeyEventArgs(V->Viewport,FInputDeviceId::CreateFromInternalId(0),EKeys::MouseY,(float)Y,d,1,0ull));}
static float MouseDeg(){return .07f*4*AUGHud::Sens;} // degrees per mouse count: the engine scales mouse axes by .07 before the game sees them
void UBot::StopRec(){if(Pipe){_pclose(Pipe);Pipe=nullptr;UE_LOG(LogUG,Display,TEXT("bot: recording closed"));}}
void UBot::OnShot(int32 W,int32 Hh,const TArray<FColor>&C)
{
	if(!Shot.IsEmpty()){TArray<FColor> D=C;for(auto&c:D)c.A=255;TArray64<uint8> Png;FImageUtils::PNGCompressImageArray(W,Hh,D,Png);FFileHelper::SaveArrayToFile(Png,*Shot);Shot.Empty();}
	if(Pipe&&bWantFrame){fwrite(C.GetData(),4,C.Num(),Pipe);}bWantFrame=false;
}
void UBot::Run(const FLine&L)
{
	auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(this,0));auto N=[&](int i,float d=0){return L.A.IsValidIndex(i)?FCString::Atof(*L.A[i]):d;};const FString&C=L.C;
	if(C=="down")for(auto&k:L.A)Key(FKey(*k),true);else if(C=="up")for(auto&k:L.A)Key(FKey(*k),false);
	else if(C=="tap"){Key(FKey(*L.A[0]),true);FKey K(*L.A[0]);FTimerHandle Th;GetWorld()->GetTimerManager().SetTimer(Th,[W=TWeakObjectPtr<UBot>(this),K]{if(auto*B=W.Get())B->Key(K,false);},N(1,.08f),false);}
	else if(C=="wait")Wait=N(0);else if(C=="mark"){Mark=L.A[0];UE_LOG(LogUG,Display,TEXT("bot: mark %s t=%.2f"),*Mark,T);}
	else if(C=="look"){LookLeft=FVector2D(N(0),N(1));LookTime=N(2,.5f);}
	else if(C=="tele"&&J)J->Place(FVector(N(0),N(1),N(2)));else if(C=="view"&&J){J->View=FVector2D(N(0),N(1));if(L.A.Num()>2)J->Zoom=N(2);}
	else if(C=="size"&&J)J->SizeGoal=N(0,1);else if(C=="essence"&&J){J->Essence=(EEssence)(int)N(0);J->EssenceTime=N(1,26);}
	else if(C=="goto"&&J){Goal=FVector(N(0),N(1),N(2));GotoT=N(3,8);bGoto=true;Key(EKeys::W,true);}
	else if(C=="rec"){StopRec();const FIntPoint S=GEngine->GameViewport->Viewport->GetSizeXY();const FString F=Out/(L.A[0]+TEXT(".mp4"));IFileManager::Get().Delete(*F);const FString Cm=FString::Printf(TEXT("ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgra -s %dx%d -r 60 -i - -c:v av1_nvenc -preset p6 -cq 26 -pix_fmt p010le -movflags +faststart \"%s\""),S.X,S.Y,*F);Pipe=_popen(TCHAR_TO_ANSI(*Cm),"wb");UE_LOG(LogUG,Display,TEXT("bot: recording %s"),*F);}
	else if(C=="touching"&&J){TSet<FString> S;for(const auto&c:J->Body.Contacts)if(c.Valid)S.Add(c.Body>=0?J->BodyName(c.Body):TEXT("static"));TArray<FOverlapResult> Ov;GetWorld()->OverlapMultiByChannel(Ov,J->Com(),FQuat::Identity,ECC_GameTraceChannel1,FCollisionShape::MakeSphere(70*J->Size));for(auto&o:Ov)S.Add(GetNameSafe(o.GetActor())+TEXT("/")+GetNameSafe(o.GetComponent()));UE_LOG(LogUG,Display,TEXT("bot: at %s v=%s touching %s"),*J->Com().ToCompactString(),*J->Vel().ToCompactString(),*FString::Join(S,TEXT(", ")));}
	else if(C=="ui")bUI=N(0,1)>0;
	else if(C=="page"){if(auto*Pc=GetWorld()->GetFirstPlayerController())if(auto*Hd=Cast<AUGHud>(Pc->GetHUD()))Hd->Go((AUGHud::EPage)(int)N(0));}
	else if(C=="stoprec")StopRec();else if(C=="shot"){Shot=Out/(L.A[0]+TEXT(".png"));FScreenshotRequest::RequestScreenshot(bUI);Wait=FMath::Max(Wait,.05f);}
	else if(C=="exec")GEngine->Exec(GetWorld(),*FString::Join(L.A,TEXT(" ")));
	else if(C=="mat"&&J){if(auto*M=Cast<UMaterialInstanceDynamic>(J->Skin->GetMaterial(0))){if(L.A.Num()>2)M->SetVectorParameterValue(*L.A[0],FLinearColor(N(1),N(2),N(3),0));else M->SetScalarParameterValue(*L.A[0],N(1));}}
	else if(C=="cam"&&J){J->bFree=true;J->FreeP=FVector(N(0),N(1),N(2))*100;J->FreeR=FRotator(N(4),N(3),0);J->FreeFov=N(5,50);J->FreeFocus=N(6,8)*100;}else if(C=="nocam"&&J)J->bFree=false;
	else if(C=="complete"){if(auto*S=AStory::Get(GetWorld()))S->Complete((int)N(0),J?J->Com():FVector::ZeroVector);}
	else if(C=="realtime"){FApp::SetUseFixedTimeStep(N(0,1)<.5);FApp::SetBenchmarking(N(0,1)<.5);} // the wall clock, as a player has it
	else if(C=="expect"){Ex=L;ExT=N(2,.05f);}
	else if(C=="probe"){UE_LOG(LogUG,Display,TEXT("bot: probe %s = %.3f"),*L.A[0],Value(L.A[0]));}
	else if(C=="perf"){bPerf=true;for(auto&p:Pf)p.Reset();PfT=0;}
	else if(C=="perfend"){bPerf=false;const TCHAR*Nm[]={TEXT("wall"),TEXT("game"),TEXT("render"),TEXT("gpu"),TEXT("jelly"),TEXT("litter")};for(int k=0;k<6;k++){auto&p=Pf[k];if(!p.Num())continue;p.Sort();float s=0;for(float v:p)s+=v;UE_LOG(LogUG,Display,TEXT("bot: perf %s %-7s mean %.2f  median %.2f  p95 %.2f  worst %.2f ms (%d frames)"),L.A.Num()?*L.A[0]:TEXT(""),Nm[k],s/p.Num(),p[p.Num()/2],p[int(p.Num()*.95)],p.Last(),p.Num());}}
	else if(C=="saves"){Saves=true;IFileManager::Get().Delete(*(FPaths::ProjectSavedDir()/TEXT("underglass_bot.ini")));}
	else if(C=="bait"){PinP=FVector::ZeroVector;PinT=0;bBait=true;}
	else if(C=="pin"){bBait=false;PinP=FVector(N(0),N(1),N(2));PinT=0;}else if(C=="unpin")PinT=-1;
	else if(C=="aim"&&J)J->AimPower=N(0,1);
	else if(C=="quit"){UE_LOG(LogUG,Display,TEXT("bot: RESULT %s passes=%d fails=%d"),Fails?TEXT("FAIL"):TEXT("PASS"),Passes,Fails);StopRec();FFileHelper::SaveStringArrayToFile(Csv,*(Out/TEXT("log.csv")));UE_LOG(LogUG,Display,TEXT("bot: done %.1fs"),T);FPlatformMisc::RequestExit(false);At=Lines.Num();}
	else if(auto*Fn=Words().Find(C))(*Fn)(GetWorld(),L.A);
	else {UE_LOG(LogUG,Error,TEXT("bot: unknown %s"),*C);Fails++;}
}
double UBot::Value(const FString&K) const
{
	auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(this,0));auto*S=AStory::Get(GetWorld());
	if(K.StartsWith("done")&&S)return S->Done[FMath::Clamp(FCString::Atoi(*K.Mid(4)),0,3)];if(K=="notes"&&S)return S->Notes.Num();if(K=="life"&&S)return S->Life;if(K=="dew"&&S&&S->Dew)return S->Dew->Taken;
	if(J){if(K=="vaults")return J->Vaults;if(K=="buried")return J->CamFrames?100.f*J->CamBuried/J->CamFrames:0;if(K=="clear")return J->CamFrames?100.f-100.f*J->CamBlind/J->CamFrames:100;if(auto*Gq=AGoo::Get(GetWorld())){if(K=="liquid")return Gq->LiquidPeak;if(K=="threads")return Gq->BondPeak;if(K=="liquidms")return Gq->LiquidWorst;}if(K=="size")return J->Size;if(K=="low")return 1000-J->Com().Z;if(K=="yaw")return J->View.X;if(K=="small")return 1/FMath::Max(.01f,J->Size);if(K=="x")return J->Com().X;if(K=="y")return J->Com().Y;if(K=="z")return J->Com().Z;if(K=="speed")return J->Vel().Size();if(K=="essence")return (int)J->Essence;}
	if(K=="canup")for(TActorIterator<ACan>It(GetWorld());It;++It)return It->GetActorUpVector().Z;if(K=="canz")for(TActorIterator<ACan>It(GetWorld());It;++It)return It->GetActorLocation().Z;
	if(K=="rams")for(TActorIterator<AStandpipe>It(GetWorld());It;++It)return It->Hits;if(K=="beetle")for(TActorIterator<ABeetle>It(GetWorld());It;++It)return It->State();
	if(K=="beetlex")for(TActorIterator<ABeetle>It(GetWorld());It;++It)return It->GetActorLocation().X;if(K=="beetley")for(TActorIterator<ABeetle>It(GetWorld());It;++It)return It->GetActorLocation().Y;
	if(K=="beetled"&&J)for(TActorIterator<ABeetle>It(GetWorld());It;++It)return FVector::Dist(It->GetActorLocation(),J->Com());
	if(K=="awake"){int n=0;for(TActorIterator<AUGProp>It(GetWorld());It;++It)if(It->Mesh->IsSimulatingPhysics()&&It->Mesh->RigidBodyIsAwake()){n++;UE_LOG(LogUG,Display,TEXT("   awake %s v=%.1f w=%.1f"),*It->Mesh->GetStaticMesh()->GetName(),It->Mesh->GetPhysicsLinearVelocity().Size(),It->Mesh->GetPhysicsAngularVelocityInDegrees().Size());}return n;}
	if(K=="broken"){int n=0;for(TActorIterator<AUGProp>It(GetWorld());It;++It)n+=It->bBroken;return n;}
	if(K.StartsWith(TEXT("not:")))return Value(K.Mid(4))<=0?1:0;
	if(auto*Fn=Reads().Find(K))return (*Fn)(GetWorld());
	return -999;
}
void UBot::Tick(float Dt)
{
	Super::Tick(Dt);if(!Lines.Num())return;
#if WITH_EDITOR
	if(Warm<40||(GShaderCompilingManager&&GShaderCompilingManager->IsCompiling()&&Warm<200000)){Warm++;if(GShaderCompilingManager&&GShaderCompilingManager->IsCompiling()){GShaderCompilingManager->FinishAllCompilation();Warm=FMath::Min(Warm,20);}return;}
#else
	if(Warm<60){Warm++;return;}
#endif
	T+=Dt;auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(this,0));if(!J)return;
	{const auto&B=J->Body;float lo=1e9,hi=-1e9;for(int i=0;i<B.NS;i++){lo=FMath::Min(lo,B.X[i].z);hi=FMath::Max(hi,B.X[i].z);}Csv.Add(FString::Printf(TEXT("%.3f,%s,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%.1f,%d,%d,%.3f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f"),T,*Mark,B.Com.x,B.Com.y,B.Com.z,B.Vel.x,B.Vel.y,B.Vel.z,hi-lo,B.Touching,B.Anchored,B.VolumeRatio,B.MaxStretch,Gel::Len(B.Omega),B.SupportN.z,J->SolveMs,J->ContactMs,J->SkinMs,FApp::GetDeltaTime()*1000));}
	if(bPerf){const double n=FPlatformTime::Seconds();if(PfT>0){Pf[0].Add((n-PfT)*1000);if(n-PfT>.1)UE_LOG(LogUG,Display,TEXT("bot: hitch %.0f ms at t=%.2f"),(n-PfT)*1000,T);Pf[1].Add(FPlatformTime::ToMilliseconds(GGameThreadTime));Pf[2].Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));Pf[3].Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));Pf[4].Add(J->SolveMs+J->ContactMs+J->SkinMs);if(auto*Li=ALitter::Get(GetWorld()))Pf[5].Add(Li->Ms);}PfT=n;}
	if(PinT>=0&&bBait)for(TActorIterator<AStandpipe>P(GetWorld());P;++P)for(TActorIterator<ABeetle>B(GetWorld());B;++B){const FVector a=P->GetActorLocation();PinP=a+(B->GetActorLocation()-a).GetSafeNormal2D()*480+FVector(0,0,90);}
	if(PinT>=0){PinT=FVector::Dist2D(J->Com(),PinP)>260?PinT+Dt:0;if(PinT>(bBait?.7f:1.8f)){PinT=0;J->Place(PinP);}}
	if(LookTime>0){const float f=FMath::Min(1.f,Dt/LookTime);const FVector2D d=LookLeft*f;LookLeft-=d;LookTime-=Dt;Mouse(d.X/MouseDeg(),d.Y/MouseDeg());}
	if(bGoto){GotoT-=Dt;const FVector d=Goal-J->Com();if(d.Size2D()<70||GotoT<0){if(GotoT<0){Fails++;UE_LOG(LogUG,Error,TEXT("bot: goto %s timed out at %s yaw %.0f"),*Goal.ToString(),*J->Com().ToString(),J->View.X);}bGoto=false;Key(EKeys::W,false);}else{const float a=FMath::FindDeltaAngleDegrees(J->View.X,d.Rotation().Yaw);Mouse(FMath::Clamp(a,-240*Dt,240*Dt)/MouseDeg(),0);}}
	if(ExT>0){const double v=Value(Ex.A[0]);if(v>=FCString::Atof(*Ex.A[1])){ExT=0;Passes++;UE_LOG(LogUG,Display,TEXT("bot: ok   %s=%.2f at t=%.1f"),*Ex.A[0],v,T);}else{ExT-=Dt;if(ExT<=0){Fails++;UE_LOG(LogUG,Error,TEXT("bot: MISS %s=%.2f wanted >= %s"),*Ex.A[0],v,*Ex.A[1]);}}}
	if(Wait>0)Wait-=Dt;while(Wait<=0&&ExT<=0&&!bGoto&&LookTime<=0&&At<Lines.Num()){Keep=At+1;KeepF=Fails;KeepP=Passes;Run(Lines[At++]);}
	if(Pipe){bWantFrame=true;FScreenshotRequest::RequestScreenshot(bUI);}
}
void UBot::Deinitialize(){StopRec();UGameViewportClient::OnScreenshotCaptured().Remove(H);Super::Deinitialize();}
