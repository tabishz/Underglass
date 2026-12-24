#pragma once
#include "GameFramework/HUD.h"
#include "UGHud.generated.h"
/** Title, pause, settings and the few words the game says. Drawn in Slate so text stays sharp at any size. */
UCLASS() class UNDERGLASS_API AUGHud : public AHUD
{
	GENERATED_BODY()
public:
	AUGHud(); virtual void BeginPlay() override; virtual void Tick(float Dt) override; virtual void EndPlay(const EEndPlayReason::Type R) override;
	enum EPage{Title,Play,Pause,Settings,Confirm}; EPage Page=Play,Back=Pause; int32 Sel=0; float Fade=1,PageT=0,GoalA=0; bool bAsk=false; static float Blur; static bool Smear; void Go(EPage P); TArray<FString> Rows() const; FString Value(int32 Row) const;
	static float Sens; static float Vol; static float Render; static bool InvertY; static bool Hints; static bool Gentle; static int32 Quality; /** 0 low, 1 medium, 2 high: the shipped look */ static void LoadSettings(); static void SaveSettings(); static void Apply(UWorld* W);
	static bool bStraightIn; void Reset(bool bKeep); using Super::Reset; void Mark(); float MarkT=0;
private:
	TSharedPtr<class SWidget> W; void Choose(); void Nudge(int32 D); UPROPERTY() TObjectPtr<class UAudioComponent> Music; UPROPERTY() TObjectPtr<class UAudioComponent> Bloom; UPROPERTY() TObjectPtr<class UAudioComponent> Amb; UPROPERTY() TObjectPtr<class UAudioComponent> Under;
};
