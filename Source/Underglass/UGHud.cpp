#include "UGHud.h"
#include "Misc/App.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "Story.h"
#include "Jelly.h"
#include "Bot.h"
#include "Sound_.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SWeakWidget.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWave.h"
#include "AudioDevice.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/GameUserSettings.h"
#include "Scalability.h"
float AUGHud::Sens=.45f,AUGHud::Vol=.8f,AUGHud::Render=1.f;bool AUGHud::InvertY=false,AUGHud::Hints=true,AUGHud::Gentle=false;int32 AUGHud::Quality=2;float AUGHud::Blur=.5f;bool AUGHud::Smear=true;
class SUGHud : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SUGHud){} SLATE_END_ARGS()
	TWeakObjectPtr<AUGHud> H; void Construct(const FArguments&A,AUGHud*O){H=O;SetVisibility(EVisibility::HitTestInvisible);SetCanTick(false);}
	virtual FVector2D ComputeDesiredSize(float) const override{return FVector2D(100,100);} virtual bool ComputeVolatility() const override{return true;}
	mutable const FGeometry*G; mutable FSlateWindowElementList*E; mutable int32 L; mutable float K;
	static FSlateFontInfo F(const TCHAR*N,float S,int32 Sp=0){FSlateFontInfo f(FPaths::EngineContentDir()/TEXT("Slate/Fonts")/N,FMath::Max(1.f,S));f.LetterSpacing=Sp;return f;}
	void Text(const FString&S,float X,float Y,float Sz,FLinearColor C,float Al=.5f,int32 Sp=0,const TCHAR*N=TEXT("Roboto-Light.ttf")) const
	{
		if(S.IsEmpty()||C.A<.004f)return;const auto Fm=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();const FVector2D Sc=G->GetLocalSize();auto f=F(N,Sz*K,Sp);FVector2f M=FVector2f(Fm->Measure(S,f));
		const float Room=(float)Sc.X*.96f*(Al>.75f?X:Al<.25f?1-X:2*FMath::Min(X,1-X));if(Room>1&&M.X>Room){f=F(N,(float)(Sz*K*Room/M.X),Sp);M=FVector2f(Fm->Measure(S,f));} // a long line shrinks before it leaves the picture
		const FVector2f P((float)(X*Sc.X-M.X*Al),(float)(Y*Sc.Y-M.Y*.5f));auto Put=[&](float Dx,float Dy,const FLinearColor&Col){FSlateDrawElement::MakeText(*E,L,G->ToPaintGeometry(M,FSlateLayoutTransform(P+FVector2f(Dx*K,Dy*K))),S,f,ESlateDrawEffect::None,Col);};
		const FLinearColor Halo(0,0,0,C.A*.16f);for(int i=0;i<8;i++){const float t=i*UE_PI/4,r=i%2?4.f:2.2f;Put(FMath::Cos(t)*r,FMath::Sin(t)*r+1,Halo);}Put(0,2,FLinearColor(0,0,0,C.A*.6f));Put(0,0,C);
	}
	void Band(float Yc,float Ht,float A) const // a soft dark strip across the whole width behind a spoken line: no edge to see
	{
		const FVector2D S=G->GetLocalSize(),Z(S.X,Ht*S.Y);static const float Kk[]={0,.14f,.5f,.86f,1,.86f,.5f,.14f,0};TArray<FSlateGradientStop> St;for(int i=0;i<9;i++)St.Add(FSlateGradientStop(FVector2D(0,Z.Y*i/8.f),FLinearColor(.004f,.007f,.005f,A*Kk[i])));
		FSlateDrawElement::MakeGradient(*E,L,G->ToPaintGeometry(FVector2f(Z),FSlateLayoutTransform(FVector2f(0,(Yc-Ht*.5f)*S.Y))),St,Orient_Horizontal);L++;
	}
	void Box(float X,float Y,float W,float Ht,FLinearColor C) const{const FVector2D S=G->GetLocalSize();FSlateDrawElement::MakeBox(*E,L,G->ToPaintGeometry(FVector2f(W*S.X,Ht*S.Y),FSlateLayoutTransform(FVector2f(X*S.X,Y*S.Y))),FCoreStyle::Get().GetBrush("GenericWhiteBox"),ESlateDrawEffect::None,C);}
	void Arc(float X,float Y,float R,float A0,float A1,float W,FLinearColor C) const{const FVector2D S=G->GetLocalSize();TArray<FVector2D> P;for(int i=0;i<=48;i++){const float a=FMath::Lerp(A0,A1,i/48.f);P.Add(FVector2D(X*S.X+FMath::Sin(a)*R*K,Y*S.Y-FMath::Cos(a)*R*K));}FSlateDrawElement::MakeLines(*E,L,G->ToPaintGeometry(),P,ESlateDrawEffect::None,C,true,W*K);}
	void Diamond(float X,float Y,float R,FLinearColor C,bool Fill) const{const FVector2D S=G->GetLocalSize();const FVector2D c(X*S.X,Y*S.Y);const float r=R*K;for(int s=0;s<2;s++){const FVector2D o(0,s?0:1.5f*K);TArray<FVector2D> P={c+o+FVector2D(0,-r),c+o+FVector2D(r,0),c+o+FVector2D(0,r),c+o+FVector2D(-r,0),c+o+FVector2D(0,-r)};FSlateDrawElement::MakeLines(*E,L,G->ToPaintGeometry(),P,ESlateDrawEffect::None,s?C:FLinearColor(0,0,0,C.A*.5f),true,(Fill?3.2f:1.8f)*K);}}
	void Shade(float X,float Y,float W,float Ht,float A,int Fall) const // soft dark falloff so words stay readable over sunlight; many thin strips, no visible edge
	{
		const FVector2D S=G->GetLocalSize(),Z(W*S.X,Ht*S.Y);TArray<FSlateGradientStop> St;for(int i=0;i<=12;i++){const float u=i/12.f,k=FMath::Square(1-u)*(1+2*u);St.Add(FSlateGradientStop(FVector2D(Fall?0:Z.X*u,Fall?Z.Y*u:0),FLinearColor(.004f,.007f,.005f,A*k)));}
		FSlateDrawElement::MakeGradient(*E,L,G->ToPaintGeometry(FVector2f(Z),FSlateLayoutTransform(FVector2f(X*S.X,Y*S.Y))),St,Fall?Orient_Horizontal:Orient_Vertical);L++;
	}
	// ---- Pip's own lettering: fat jelly letters that hop in one after another and never quite sit still
	FVector2D Size(const FString&S,float Sz,const TCHAR*N,int32 Sp=0) const{const auto Fm=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();const FVector2D Sc=G->GetLocalSize(),M=FVector2D(Fm->Measure(S,F(N,Sz*K,Sp)));return FVector2D(M.X/Sc.X,M.Y/Sc.Y);}
	void Pill(float X,float Y,float W,float Ht,FLinearColor C,float Rad=-1) const // top left, in screen fractions; radius in 1080p pixels
	{
		static const FSlateRoundedBoxBrush Round(FLinearColor::White);static const FSlateRoundedBoxBrush Soft(FLinearColor::White,26.f);const FVector2D S=G->GetLocalSize();FSlateDrawElement::MakeBox(*E,L,G->ToPaintGeometry(FVector2f(W*S.X,Ht*S.Y),FSlateLayoutTransform(FVector2f(X*S.X,Y*S.Y))),Rad<0?&Round:&Soft,ESlateDrawEffect::None,C);
	}
	void Dot(float X,float Y,float Rx,float Ry,FLinearColor C) const{const FVector2D S=G->GetLocalSize();Pill(X-Rx*K/S.X,Y-Ry*K/S.Y,2*Rx*K/S.X,2*Ry*K/S.Y,C);}
	void Face(float X,float Y,float R,float A,float Talk=0) const // Pip, small: breathes, blinks, looks about, bounces while talking
	{
		const double t=FApp::GetCurrentTime();const FVector2D S=G->GetLocalSize();const float q=.05f*FMath::Sin(t*3.1)+Talk*.10f*FMath::Abs(FMath::Sin(t*11)),Rx=R*(1-q*.6f),Ry=R*(.94f+q),px=K/S.X,py=K/S.Y;Y-=Talk*R*.10f*FMath::Abs(FMath::Sin(t*5.5))*py;
		Dot(X,Y+3*py,Rx+3,Ry+3,FLinearColor(0,.02f,0,A*.45f));Dot(X,Y,Rx,Ry,FLinearColor(.045f,.30f,.025f,A));L++;Dot(X,Y+R*.10f*py,Rx*.90f,Ry*.84f,FLinearColor(.11f,.58f,.06f,A));L++;Dot(X-R*.40f*px,Y-R*.56f*py,R*.26f,R*.11f,FLinearColor(.85f,1,.78f,A*.75f));L++;
		const float Bl=FMath::Fmod(t,3.7)<.13?.10f:1.f,lx=R*.07f*FMath::Sin(t*.83)+R*.04f*FMath::Sin(t*2.3);for(int i=-1;i<=1;i+=2){Dot(X+i*R*.36f*px,Y-R*.06f*py,R*.29f,R*.29f*Bl,FLinearColor(.93f,.93f,.88f,A));}L++;for(int i=-1;i<=1;i+=2)Dot(X+(i*R*.36f+lx)*px,Y-R*.04f*py,R*.155f,R*.155f*Bl,FLinearColor(.006f,.008f,.006f,A));L++;
	}
	void Jelly(const FString&S,float X,float Y,float Sz,float A,float Al,float Age,FLinearColor Top=FLinearColor(1,.95f,.80f),FLinearColor Edge=FLinearColor(.012f,.085f,.012f)) const
	{
		if(S.IsEmpty()||A<.004f)return;const auto Fm=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();const FVector2D Sc=G->GetLocalSize();auto f=F(TEXT("Roboto-Black.ttf"),Sz*K,24);float Wd=(float)Fm->Measure(S,f).X;const float Room=(float)Sc.X*.9f;if(Wd>Room){f=F(TEXT("Roboto-Black.ttf"),Sz*K*Room/Wd,24);Wd=(float)Fm->Measure(S,f).X;}
		auto Of=f;Of.OutlineSettings=FFontOutlineSettings(FMath::Max(2,FMath::RoundToInt(Sz*K*.175f)),Edge);auto Rf=f;const int32 Ro=FMath::Max(1,FMath::RoundToInt(Sz*K*.05f));/* an outline in the letter's own colour rounds every corner off */
		const bool Scared=S.StartsWith(TEXT("UH OH"))||S.Contains(TEXT("FROST")),Whee=S.Contains(TEXT("OOO"))||S.Contains(TEXT("AAA")),Yay=S.EndsWith(TEXT("!"))||S.EndsWith(TEXT("!\u201d"));const double t=FApp::GetCurrentTime();const float X0=(float)(X*Sc.X)-Wd*Al;
		for(int pass=0;pass<2;pass++){for(int i=0;i<S.Len();i++)
		{
			const FString c=S.Mid(i,1);if(c==TEXT(" "))continue;const float u=FMath::Clamp((Age-i*.026f)/.34f,0.f,1.f);if(u<=0)continue;const float b=1+2.7f*FMath::Cube(u-1)+1.7f*FMath::Square(u-1);const FVector2f M=FVector2f(Fm->Measure(c,f));const float ox=(float)Fm->Measure(S.Left(i),f).X;
			float an=(1-u)*.5f+.055f*FMath::Sin(t*2.1+i*1.7),dy=-Sz*K*.06f*FMath::Sin(t*2.7-i*.55)+(1-b)*Sz*K*.7f,dx=0,Sq=FMath::Max(.05f,b);
			if(Scared){const float q=FMath::FloorToFloat(t*22)+i*7.3f;dx+=Sz*K*.045f*FMath::Sin(q*12.7f);dy+=Sz*K*.045f*FMath::Sin(q*8.1f);an+=.07f*FMath::Sin(q*5.3f);}else if(Whee){dy-=Sz*K*.17f*FMath::Sin(t*8-i*.75);an+=.13f*FMath::Cos(t*8-i*.75);}else if(Yay){const float h=FMath::Max(0.f,(float)FMath::Sin(t*5.2-i*.42));dy-=Sz*K*.13f*FMath::Pow(h,3.f);Sq*=1+.05f*FMath::Pow(h,3.f);if(c==TEXT("!")){an+=.20f*FMath::Sin(t*13);Sq*=1.12f;}}const FVector2f P(X0+ox+dx+M.X*(1-Sq)*.5f,(float)(Y*Sc.Y)-M.Y*.5f+dy+M.Y*(1-Sq)*.5f);
			const FLinearColor Cc=pass?FMath::Lerp(Top,FLinearColor(.62f,1,.30f),.5f+.5f*FMath::Sin(i*.8f)):Edge;FLinearColor Cd=Cc;Cd.A=A;FLinearColor Oc=Edge;Oc.A=A;if(!pass)Of.OutlineSettings.OutlineColor=Oc;else Rf.OutlineSettings=FFontOutlineSettings(Ro,Cd);
			FSlateDrawElement::MakeText(*E,L,G->ToPaintGeometry(M,FSlateLayoutTransform(Sq,P+FVector2f(0,pass?0.f:Sz*K*.05f)),FSlateRenderTransform(FQuat2D(an)),FVector2f(.5f,.5f)),c,pass?Rf:Of,ESlateDrawEffect::None,Cd);
		}L++;}
	}
	// ---- a thought: a fat little cloud over Pip's head, lit from above, with bubbles climbing up to it
	mutable FVector2D Cp=FVector2D(-1,-1),Cz=FVector2D(0,0);mutable double CloudT=0,BornT=0;mutable FString Was;
	// ---- thoughts he has had stay with him: the last one readable for a while, then little soap bubbles in the corner. TAB opens them all
	struct FKept{FString S;double T=0;FVector2D P=FVector2D(-1,-1),Z=FVector2D(17,17);float O=1;bool Goal=false;};mutable TArray<FKept> Kept;mutable FString Now_;mutable bool NowGoal=false;mutable float CloudBars=0;mutable double KeptT=0;
	void Having(const FString&S,bool Goal) const // what he is thinking this moment; when that changes, the thought before it is kept
	{
		if(S==Now_)return;if(!Now_.IsEmpty()){const FString O=Now_;const bool Og=NowGoal;Kept.RemoveAll([&](const FKept&k){return k.S==O||(Og&&k.Goal);});FKept k;k.S=O;k.T=FApp::GetCurrentTime();k.Goal=Og;k.P=Cp;Kept.Insert(k,0);if(Kept.Num()>5)Kept.SetNum(5);}
		Now_=S;NowGoal=Goal;Kept.RemoveAll([&](const FKept&k){return k.S==S||(Goal&&k.Goal);});
	}
	void Keep(bool Cloud,bool Ask,float A) const
	{
		const double t=FApp::GetCurrentTime();const float Dt=FMath::Min(.1f,(float)(t-KeptT));KeptT=t;if(A<.01f||!Kept.Num())return;const FVector2D S=G->GetLocalSize();const float W1=(float)S.X/K;const TCHAR*N=TEXT("Roboto-Bold.ttf");
		float y=Cloud?(float)(Cp.Y+Cz.Y+92):46;float x=W1-52;int n=0;
		for(auto&k:Kept)
		{
			const bool Open=Ask||(n==0&&t-k.T<9&&!Cloud);k.O=FMath::FInterpTo(k.O,Open?1.f:0.f,Dt,7);TArray<FString>Ln;float Wd=0;Wrap(k.S,34,Ln);for(auto&l:Ln)Wd=FMath::Max(Wd,(float)(Size(l,17,N,4).X*W1));
			const FVector2D Zo(Wd*.5f+27,Ln.Num()*11.5+12),Zt=FMath::Lerp(FVector2D(21,21),Zo,FMath::SmoothStep(0.f,1.f,k.O));k.Z=Zt;FVector2D To;if(Open){To=FVector2D(W1-34-Zt.X,y+Zt.Y);y+=Zt.Y*2+10;x=W1-52;}else{To=FVector2D(x,y+24+(n%2)*16);x-=47;}
			if(k.P.X<0)k.P=To;k.P+=(To-k.P)*(1-FMath::Exp(-6.f*Dt));const FVector2D c=k.P+FVector2D(3*FMath::Sin(t*.8+n*2.1),4*FMath::Sin(t*1.1+n*1.3));const float a=A*(1-.11f*n),px=1/W1,py=1/1080.f;auto Soap=[&](float g,FLinearColor C){C.A*=a;const float R=FMath::Min(26.f,(float)(Zt.Y-g));(void)R;Pill((float)(c.X-Zt.X+g)*px,(float)(c.Y-Zt.Y+g)*py,(float)(Zt.X-g)*2*px,(float)(Zt.Y-g)*2*py,C,k.O>.5f&&Ln.Num()>2?26:-1);};
			Soap(-2,FLinearColor(0,.02f,.01f,.16f));Soap(0,FLinearColor(.80f,.97f,1,.46f));L++;Soap(2,FLinearColor(.03f,.13f,.10f,.30f+.14f*k.O));L++;
			Dot((float)(c.X-Zt.X+10+3*k.O)*px,(float)(c.Y-Zt.Y+9)*py,4.5f,3.2f,FLinearColor(1,1,1,.62f*a));Dot((float)(c.X+Zt.X-9-3*k.O)*px,(float)(c.Y+Zt.Y-8)*py,2.4f,1.8f,FLinearColor(1,.80f,.95f,.42f*a));L++;
			const FLinearColor Tc=k.Goal?FLinearColor(.62f,1,.30f):FLinearColor(.97f,.96f,.88f);if(k.O>.75f){float ly=(float)(c.Y-(Ln.Num()-1)*11.5f);for(auto&l:Ln){Text(l,(float)c.X*px,ly*py,17,FLinearColor(Tc.R,Tc.G,Tc.B,a*(k.O-.75f)*4),.5f,4,N);ly+=23;}}
			else if(k.O<.25f)Text(k.Goal?TEXT("!"):k.S.Contains(TEXT("?"))?TEXT("?"):k.S.Contains(TEXT("!"))?TEXT("!"):TEXT("~"),(float)c.X*px,(float)c.Y*py,22,FLinearColor(Tc.R,Tc.G,Tc.B,a*(.25f-k.O)*3.6f),.5f,0,TEXT("Roboto-Black.ttf"));L++;n++;
		}
	}
	static void Wrap(const FString&S,int32 W,TArray<FString>&Out){TArray<FString>P;S.ParseIntoArray(P,TEXT(" "));if(S.Len()>W){const int32 n=FMath::CeilToInt(S.Len()/(float)W);W=FMath::Max(W/2,FMath::CeilToInt(S.Len()/(float)n)+4);}FString Ln;for(auto&w:P){if(Ln.Len()&&Ln.Len()+1+w.Len()>W){Out.Add(Ln);Ln=w;}else Ln+=(Ln.Len()?TEXT(" "):TEXT(""))+w;}if(Ln.Len())Out.Add(Ln);}
	void Puffs(FVector2D c,FVector2D h,float A,float Grow) const // centre and half size in 1080p pixels
	{
		const FVector2D S=G->GetLocalSize();const double t=FApp::GetCurrentTime();const int n=FMath::Clamp((int)((h.X+h.Y)/13),14,40);struct FP{float x,y,r;};TArray<FP>P;
		const float Pm=(float)(4*(h.X+h.Y));for(int i=0;i<n;i++){const float k=FMath::Frac(FMath::Sin(i*12.99f)*437.58f),br=1+.035f*FMath::Sin(t*1.3+i*2.1);float d=FMath::Fmod((i+.35f*k)*Pm/n,Pm),x,y;if(d<2*h.X){x=-h.X+d;y=-h.Y;}else if((d-=2*h.X)<2*h.Y){x=h.X;y=-h.Y+d;}else if((d-=2*h.Y)<2*h.X){x=h.X-d;y=h.Y;}else{d-=2*h.X;x=-h.X;y=h.Y-d;}
			const float Cr=FMath::Square(FMath::Abs(x)/(float)h.X)*FMath::Square(FMath::Abs(y)/(float)h.Y),Mid=1-FMath::Square(FMath::Abs(x)/(float)h.X);x*=1-.05f*Cr;y*=1-.16f*Cr;P.Add({x*Grow,(y+(y<0?-9:5)*Mid)*Grow,(31+17*k+(y<0?8:0))*br*Grow});}
		auto Lay=[&](float dx,float dy,float sc,FLinearColor C){C.A*=A;for(auto&p:P)Dot((float)((c.X+p.x*(1-.0f)+dx)*K/S.X),(float)((c.Y+p.y+dy)*K/S.Y),p.r*sc,p.r*sc,C);Pill((float)((c.X-h.X*Grow+dx)*K/S.X),(float)((c.Y-h.Y*Grow+dy)*K/S.Y),(float)(2*h.X*Grow*K/S.X),(float)(2*h.Y*Grow*K/S.Y),C,26);L++;};
		Lay(0,13,1.05f,FLinearColor(.0f,.012f,.004f,.16f));Lay(0,7,1.03f,FLinearColor(0,.012f,.004f,.22f));Lay(0,3,1.f,FLinearColor(.36f,.46f,.50f,.97f));Lay(0,-1,.97f,FLinearColor(.60f,.68f,.68f,1));Lay(-1,-5,.91f,FLinearColor(.80f,.84f,.80f,1));Lay(-3,-9,.80f,FLinearColor(.93f,.93f,.87f,1));
		for(auto&p:P)if(p.y<0)Dot((float)((c.X+p.x-p.r*.22f)*K/S.X),(float)((c.Y+p.y-p.r*.42f)*K/S.Y),p.r*.42f,p.r*.30f,FLinearColor(1,1,.97f,.55f*A));L++;
	}
	/** Big hops in as jelly letters, the rest is Pip's small print; lines starting with * are the clue */
	void Think(const FString&Bg,const TArray<FString>&Ln,FVector2D Head,bool Seen,float A,float Age,float Talk) const
	{
		if(A<.004f)return;const FVector2D S=G->GetLocalSize();const float W1=(float)S.X/K;const TCHAR*Fn=TEXT("Roboto-Bold.ttf"),*Fb=TEXT("Roboto-Bold.ttf");float Wd=Bg.IsEmpty()?0:(float)(Size(Bg,33,TEXT("Roboto-Black.ttf"),24).X*W1);for(auto&l:Ln){const bool Cl=l.StartsWith(TEXT("*"));Wd=FMath::Max(Wd,(float)(Size(Cl?l.Mid(1):l,22,Fb,6).X*W1)+6);}
		FVector2D h(Wd*.5f+16,(Bg.IsEmpty()?0:25)+Ln.Num()*13.5f+3);const double Now=FApp::GetCurrentTime();const float Dt=FMath::Min(.1f,(float)(Now-CloudT));const bool New=Now-CloudT>.3;CloudT=Now;
		const FVector2D To(W1-h.X-88,h.Y+(CloudBars>.01f?150:82));if(New||Cp.X<0){Cp=Seen?FMath::Lerp(To,FVector2D(Head.X*W1,Head.Y*1080-90),.55):To;Cz=h;}Cp+=(To-Cp)*(1-FMath::Exp(-7.f*Dt));Cz+=(h-Cz)*(1-FMath::Exp(-11.f*Dt));
		const float u=FMath::Clamp(Age/.38f,0.f,1.f),Gr=1+2.2f*FMath::Cube(u-1)+1.2f*FMath::Square(u-1);const FVector2D c=Cp+FVector2D(4*FMath::Sin(Now*.9),5*FMath::Sin(Now*1.4));
		if(Seen){const FVector2D a(Head.X*W1,Head.Y*1080),b=c+FVector2D(-Cz.X*.55,Cz.Y+34),dr=(a-b).GetSafeNormal();for(int i=0;i<3;i++){const FVector2D q=b+dr*(4+i*(25-i*3))+FVector2D(3*FMath::Sin(Now*1.7+i*1.9),3*FMath::Sin(Now*2.3+i));const float r=(13-3.8f*i)*FMath::Clamp(Age*6-(2-i),0.f,1.f);Dot(q.X/W1,(q.Y+3)/1080,r+1,r+1,FLinearColor(0,.012f,.004f,.25f*A));L++;Dot(q.X/W1,q.Y/1080,r,r,FLinearColor(.60f,.68f,.68f,A));L++;Dot((q.X-r*.1f)/W1,(q.Y-r*.16f)/1080,r*.82f,r*.8f,FLinearColor(.94f,.94f,.88f,A));L++;}}
		const float Shr=FMath::SmoothStep(0.f,.75f,A);Puffs(c,Cz,FMath::Min(1.f,A*6),FMath::Max(.05f,Gr*(Age>.4f?Shr:1.f)));if(!Seen)Face((float)((c.X-Cz.X-34)/W1),(float)((c.Y+Cz.Y*.3f)/1080),46,A,Talk);const float Ta=(Age>.4f?FMath::Clamp(A*2.5f-1.3f,0.f,1.f):A)*FMath::Clamp((Age-.12f)*5,0.f,1.f);float y=(float)(c.Y-h.Y+2);
		if(!Bg.IsEmpty()){Jelly(Bg,(float)(c.X/W1),(y+19)/1080,33,Ta,.5f,Age-.1f,FLinearColor(.16f,.72f,.06f));y+=51;}
		float Ch=Age-.16f-(Bg.IsEmpty()?0.f:Bg.Len()*.026f);for(auto&l:Ln){const bool Cl=l.StartsWith(TEXT("*"));const FString Tx=Cl?l.Mid(1):l;Lively(Tx,(float)(c.X/W1),(y+13)/1080,22,Cl?FLinearColor(.030f,.22f,.012f,Ta):FLinearColor(.030f,.045f,.036f,Ta),Cl?FLinearColor(.62f,.20f,.0f,Ta):FLinearColor(.045f,.36f,.015f,Ta),Fb,Ch);Ch-=Tx.Len()/85.f;y+=27;}
	}
	/** Pip's own handwriting: round letters that pop in as they are thought of. SHOUTED words shake and change colour, ! hops, ? tips its head, ... trails off, cold words shiver, giggles wobble. */
	void Lively(const FString&S,float X,float Y,float Sz,FLinearColor C,FLinearColor Loud,const TCHAR*N,float Age) const
	{
		if(S.IsEmpty()||C.A<.004f||Age<=0)return;const auto Fm=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();const FVector2D Sc=G->GetLocalSize();auto f=F(N,Sz*K,6);const int32 Ro=FMath::Max(1,FMath::RoundToInt(Sz*K*.035f));const double t=FApp::GetCurrentTime();const float X0=(float)(X*Sc.X)-(float)Fm->Measure(S,f).X*.5f,U=Sz*K;
		int w0=0;while(w0<S.Len())
		{
			int w1=w0;while(w1<S.Len()&&S[w1]!=TEXT(' '))w1++;const FString W=S.Mid(w0,w1-w0),Lw=W.ToLower();int Up=0,Lo=0;for(TCHAR q:W){if(FChar::IsUpper(q))Up++;else if(FChar::IsLower(q))Lo++;}
			const bool Shout=Up>1&&Lo==0,Cold=Lw.Contains(TEXT("cold"))||Lw.Contains(TEXT("freez"))||Lw.Contains(TEXT("thaw"))||Lw.Contains(TEXT("solid")),Giggle=Lw.StartsWith(TEXT("heh"))||Lw.Contains(TEXT("tickl"))||Lw.Contains(TEXT("wobbl"))||Lw.Contains(TEXT("boing")),Bang=W.Contains(TEXT("!"));
			for(int i=w0;i<w1;i++)
			{
				const float u=FMath::Clamp((Age-i/85.f)/.16f,0.f,1.f);if(u<=0)break;const FString c=S.Mid(i,1);const float b=1+3.2f*FMath::Cube(u-1)+2.2f*FMath::Square(u-1),ox=i?(float)Fm->Measure(S.Left(i),f).X:0.f;float dx=0,dy=(1-u)*U*.5f-U*.018f*FMath::Sin(t*2.4-i*.5),an=(1-u)*.6f,Sq=FMath::Max(.05f,b);
				if(Shout){const float q=FMath::FloorToFloat(t*17)+i*3.1f;dx+=U*.045f*FMath::Sin(q*12.7f);dy+=U*.055f*FMath::Sin(q*7.9f);an+=.07f*FMath::Sin(q*4.7f);Sq*=1.09f;}
				if(Cold){dx+=U*.030f*FMath::Sin(t*46+i*2);}if(Giggle){dy-=U*.11f*FMath::Sin(t*9-i*.9);an+=.13f*FMath::Sin(t*9-i*.9+1);}
				if(Bang&&!Shout)dy-=U*.10f*FMath::Pow(FMath::Max(0.f,(float)FMath::Sin(t*4.6-(i-w0)*.35)),4.f);
				if(c==TEXT("!")){dy-=U*.22f*FMath::Abs(FMath::Sin(t*6.5));an+=.16f*FMath::Sin(t*13);Sq*=1.12f;}else if(c==TEXT("?"))an+=.24f*FMath::Sin(t*3.2);else if(c==TEXT(".")&&((i+1<S.Len()&&S[i+1]==TEXT('.'))||(i&&S[i-1]==TEXT('.'))))dy-=U*.20f*FMath::Max(0.f,(float)FMath::Sin(t*5-i*.9));
				FLinearColor Cc=Shout?Loud:C;Cc.A=C.A*FMath::Min(1.f,u*3);auto Rf=f;Rf.OutlineSettings=FFontOutlineSettings(Ro,Cc);const FVector2f M=FVector2f(Fm->Measure(c,f));const FVector2f P(X0+ox+dx+M.X*(1-Sq)*.5f,(float)(Y*Sc.Y)-M.Y*.5f+dy+M.Y*(1-Sq)*.5f);
				FSlateDrawElement::MakeText(*E,L+1,G->ToPaintGeometry(M,FSlateLayoutTransform(Sq,P),FSlateRenderTransform(FQuat2D(an)),FVector2f(.5f,.5f)),c,Rf,ESlateDrawEffect::None,Cc);
			}
			w0=w1+1;
		}
	}
	virtual int32 OnPaint(const FPaintArgs&,const FGeometry&Ge,const FSlateRect&,FSlateWindowElementList&El,int32 La,const FWidgetStyle&,bool) const override
	{
		if(!H.IsValid()||!H->GetWorld())return La;G=&Ge;E=&El;L=La+1;K=Ge.GetLocalSize().Y/1080.f;auto*S=AStory::Get(H->GetWorld());auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(H.Get(),0));const FLinearColor Ink(.96f,.93f,.84f),Dim(.80f,.78f,.68f);auto C=[](FLinearColor c,float a){c.A=FMath::Clamp(a,0.f,1.f);return c;};
		if(S&&S->Bars>.001f){const float b=.095f*FMath::SmoothStep(0.f,1.f,S->Bars);Box(0,0,1,b,FLinearColor(0,0,0,1));Box(0,1-b,1,b,FLinearColor(0,0,0,1));}
		if(H->Page==AUGHud::Play&&S&&J)
		{
			auto*Pc0=H->GetOwningPlayerController();FVector2D Hd(.5,.6);bool Seen=false;{int vx=0,vy=0;if(Pc0){Pc0->GetViewportSize(vx,vy);FVector Ep;FRotator Er;Pc0->GetPlayerViewPoint(Ep,Er);const FVector Hw=J->Com()+Er.RotateVector(FVector(0,0,58*J->Size));if(vx&&Pc0->ProjectWorldLocationToScreen(Hw,Hd,false)){Hd.X/=vx;Hd.Y/=vy;Seen=Hd.X>.05&&Hd.X<.95&&Hd.Y>.20&&Hd.Y<.97&&FVector::Dist(Ep,J->Com())<2600*FMath::Max(1.f,J->Size)&&(S->Shots_()==0);}}}
			TArray<FString> Ln;const double Now=FApp::GetCurrentTime();CloudBars=S->Bars;bool Cloud=true;
			if(S->SayT>0&&(!S->Big.IsEmpty()||!S->Small.IsEmpty())){const float Age=S->SayLen-S->SayT;Having(S->Small.IsEmpty()?S->Big:S->Small,false);Wrap(S->Small,38,Ln);Think(S->Big,Ln,Hd,Seen,FMath::Min(1.f,FMath::Min(Age*4,S->SayT*2.5f)),Age,FMath::Clamp(2.2f-Age,0.f,1.f));BornT=0;}
			else if(H->GoalA>.01f&&S->Bars<.01f&&(!S->Quiet_||H->bAsk)){if(BornT==0)BornT=Now;{const auto Gs=S->Goals();int Bi=-1;double Bd=1e18;for(int i=0;i<Gs.Num()&&Bi<0;i++)if(!Gs[i].Done)Bi=i;(void)Bd;if(Bi>=0){Having(Gs[Bi].Text,true);Wrap(Gs[Bi].Text,38,Ln);TArray<FString>W2;Wrap(Gs[Bi].How,38,W2);for(auto&w:W2)Ln.Add(TEXT("*")+w);}}if(!Ln.Num())Ln.Add(TEXT("I did it! I actually did it!"));Think(TEXT(""),Ln,Hd,Seen,H->GoalA,(float)(Now-BornT),.3f);}
			else if(S->NoteT>0&&S->RideT<0){Having(S->NoteText,false);Wrap(S->NoteText,36,Ln);const float Age=S->NoteLen-S->NoteT;Think(TEXT(""),Ln,Hd,Seen,FMath::Min(1.f,FMath::Min(Age*4,S->NoteT*2)),Age,.4f);BornT=0;}else{BornT=0;Cloud=false;Having(TEXT(""),false);}
			Keep(Cloud,H->bAsk,1-FMath::Clamp(S->Bars*4,0.f,1.f));
			if(AUGHud::Hints&&S->HintT>0&&S->SayT<=0&&S->Bars<.01f){const float a=FMath::Min(1.f,FMath::Min((5.5f-S->HintT)*2,S->HintT*2));const float Wd=(float)Size(S->Hint,22,TEXT("Roboto-Medium.ttf"),10).X+.04f;Pill(.5f-Wd*.5f,.872f-.026f,Wd,.052f,FLinearColor(.010f,.030f,.012f,.72f*a));L++;Text(S->Hint,.5f,.872f,22,C(Ink,a),.5f,10,TEXT("Roboto-Medium.ttf"));}
			if(J->Essence!=EEssence::None&&S->Bars<.01f){const FLinearColor Ec=J->Essence==EEssence::Honey?FLinearColor(1,.62f,.12f):J->Essence==EEssence::Frost?FLinearColor(.62f,.88f,1):FLinearColor(.3f,1,.68f);const float t=J->EssenceTime/26.f,Ry=H->GoalA>.01f?.865f:.925f;Text(J->Essence==EEssence::Honey?TEXT("sticky!"):J->Essence==EEssence::Frost?TEXT("frozen! hold R"):TEXT("glowing!"),.5f+30.f/1920,Ry,19,C(Ec,.95f),0,4,TEXT("Roboto-Black.ttf"));Arc(.5f,Ry,21,0,UE_TWO_PI,2,C(Dim,.18f));Arc(.5f,Ry,21,0,UE_TWO_PI*FMath::Clamp(t,0.f,1.f),3.2f,C(Ec,J->EssenceTime<5?.5f+.5f*FMath::Sin(J->EssenceTime*9):.95f));}
			if(H->GoalA>.01f&&S->Bars<.01f)
			{
				const float a=H->GoalA;const auto Gs=S->Goals();auto*PC=H->GetOwningPlayerController();const FVector2D Sz=G->GetLocalSize();static const TCHAR*Nm[]={TEXT("THE CAN"),TEXT("THE BELL"),TEXT("THE PIPE"),TEXT("THE FOUNTAIN")};
				{const FString St=FString::Printf(TEXT("%.0f grams of Pip   \u00b7   %d of %d dew   \u00b7   %d of %d keepsakes"),14*FMath::Pow(J->Size,3.f),S->Dew?S->Dew->Taken:0,S->Dew?S->Dew->Total:0,S->Remembered(),(int)AStory::MemoryCount);const float Wd=(float)Size(St,18,TEXT("Roboto-Medium.ttf"),6).X+.035f;Pill(.5f-Wd*.5f,.945f-.021f,Wd,.042f,FLinearColor(.010f,.030f,.012f,.66f*a));L++;Text(St,.5f,.945f,18,C(Ink,a),.5f,6,TEXT("Roboto-Medium.ttf"));}
				int vx=0,vy=0;if(PC)PC->GetViewportSize(vx,vy);const float Lo=S->SayT>0?.67f:.88f; // markers stay above a spoken line
				int Shown=0;for(auto&g:Gs){const TCHAR*Mn=Nm[g.Id];FVector2D q;if(g.Done||!vx||(Shown&&!H->bAsk))continue;Shown++;/* one thing at a time; TAB shows them all */const bool Fr=PC->ProjectWorldLocationToScreen(g.At,q,false);float px=q.X/vx,py=q.Y/vy;if(!Fr||px<.075f||px>.925f||py<.32f||py>Lo){FVector Ep;FRotator Er;PC->GetPlayerViewPoint(Ep,Er);const FVector l=Er.UnrotateVector(g.At-Ep);if(!Fr||l.X<=0){px=l.Y>0?.925f:.075f;py=.5f;}px=FMath::Clamp(px,.075f,.925f);py=FMath::Clamp(py,.30f,Lo);}{const float W1=(float)Sz.X/K,cx=(float)(Cp.X/W1),cy=(float)(Cp.Y/1080),hx=(float)((Cz.X+80)/W1),hy=(float)((Cz.Y+62)/1080);if(FMath::Abs(px-cx)<hx&&FMath::Abs(py-cy)<hy){const float Up=cy-hy-.035f;if(Up>.07f)py=Up;else px=px<cx?cx-hx-.03f:cx+hx+.03f;}}{const float bb=2*FMath::Sin((float)FApp::GetCurrentTime()*3+g.Id);Dot(px,py+bb/1080,13,13,FLinearColor(0,.02f,0,.45f*a));L++;Dot(px,py+bb/1080,10,10,FLinearColor(.16f,.72f,.06f,a));L++;Dot(px-.0015f,py+(bb-4)/1080,3.6f,2.6f,FLinearColor(1,1,1,.85f*a));L++;}Jelly(Mn,px,py-.034f,19,a,.5f,9);Text(FString::Printf(TEXT("%.0f cm"),FVector::Dist(g.At,J->Com())/33.f),px,py+.030f,16,C(Ink,a*.9f),.5f,20,TEXT("Roboto-Medium.ttf"));}
			}
			if(J->In.Aim&&J->AimPower>.01f){Arc(.5f,.925f,28,-2.4f,-2.4f+4.8f*J->AimPower,3.f,C(Ink,.9f));Text(TEXT("power"),.5f,.925f+40.f/1080,16,C(Ink,.9f),.5f,4,TEXT("Roboto-Black.ttf"));}
		}
		if(H->Page!=AUGHud::Play)
		{
			const float a=FMath::Min(1.f,H->PageT*2.2f);const bool T=H->Page==AUGHud::Title;Box(0,0,1,1,FLinearColor(.005f,.008f,.006f,(T?.04f:.30f)*a));Shade(0,0,.62f,1,.80f*a,0);
			if(T){Jelly(TEXT("UNDERGLASS"),.083f,.27f,104,a,0,H->PageT-.25f);Text(TEXT("one small jelly, one enormous cannonball"),.089f,.355f,23,C(Ink,a*.95f),0,10,TEXT("Roboto-Medium.ttf"));}else Jelly(H->Page==AUGHud::Settings?TEXT("SETTINGS"):H->Page==AUGHud::Confirm?TEXT("START OVER?"):TEXT("HANG ON A SEC"),.085f,.29f,54,a,0,H->PageT);
			const auto R=H->Rows();for(int i=0;i<R.Num();i++){const bool on=i==H->Sel;const float y=H->Page==AUGHud::Settings?.37f+i*.044f:(T?.60f:.42f)+i*.058f;const FString v=H->Value(i);if(v.IsEmpty()){if(on)Face(.076f,y,17,a,.6f);Text(R[i],.093f,y,on?29:24,C(on?FLinearColor(.62f,1,.30f):Ink,a*(on?1:.92f)),0,10,TEXT("Roboto-Black.ttf"));}else{if(on)Face(.076f,y,17,a,.6f);Text(R[i],.093f,y,on?25:22,C(on?FLinearColor(.62f,1,.30f):Ink,a*(on?1:.92f)),0,10,TEXT("Roboto-Black.ttf"));Text(v,.245f,y,on?25:22,C(on?Ink:Dim,a),0,10,TEXT("Roboto-Bold.ttf"));}}
			Text(TEXT("arrows or mouse wheel to choose   \u00b7   Enter or click   \u00b7   Esc to go back"),.093f,.93f,18,C(Ink,a*.85f),0,10,TEXT("Roboto-Medium.ttf"));
		}
		if(H->Fade>0)L++,Box(0,0,1,1,FLinearColor(0,0,0,FMath::Clamp(H->Fade,0.f,1.f)));return L+1;
	}
};
AUGHud::AUGHud(){PrimaryActorTick.bCanEverTick=true;PrimaryActorTick.bTickEvenWhenPaused=true;}
void AUGHud::LoadSettings(){const TCHAR*S=TEXT("Underglass");const FString F=GGameUserSettingsIni;GConfig->GetFloat(S,TEXT("Sens"),Sens,F);GConfig->GetFloat(S,TEXT("Vol"),Vol,F);GConfig->GetFloat(S,TEXT("Render"),Render,F);GConfig->GetBool(S,TEXT("InvertY"),InvertY,F);GConfig->GetBool(S,TEXT("Hints"),Hints,F);GConfig->GetBool(S,TEXT("Gentle"),Gentle,F);GConfig->GetInt(S,TEXT("Quality"),Quality,F);GConfig->GetFloat(S,TEXT("Blur"),Blur,F);GConfig->GetBool(S,TEXT("Smear"),Smear,F);Quality=FMath::Clamp(Quality,0,2);}
void AUGHud::SaveSettings(){const TCHAR*S=TEXT("Underglass");const FString F=GGameUserSettingsIni;GConfig->SetFloat(S,TEXT("Sens"),Sens,F);GConfig->SetFloat(S,TEXT("Vol"),Vol,F);GConfig->SetFloat(S,TEXT("Render"),Render,F);GConfig->SetBool(S,TEXT("InvertY"),InvertY,F);GConfig->SetBool(S,TEXT("Hints"),Hints,F);GConfig->SetBool(S,TEXT("Gentle"),Gentle,F);GConfig->SetInt(S,TEXT("Quality"),Quality,F);GConfig->SetFloat(S,TEXT("Blur"),Blur,F);GConfig->SetBool(S,TEXT("Smear"),Smear,F);GConfig->Flush(false,F);}
// High is the look as shipped and is left alone until the player moves away from it. Lower settings never take the jelly's refraction, its sharp reflections or the bounced light.
static void UGQuality(int32 Q)
{
	static int32 Shown=2;if(Q==Shown)return;Shown=Q;const bool Lw=Q==0;const int32 A=Q==2?3:2,B=Q==2?3:Lw?1:2;
	Scalability::FQualityLevels V=Scalability::GetQualityLevels();V.ViewDistanceQuality=A;V.GlobalIlluminationQuality=A;V.ReflectionQuality=A;V.TextureQuality=A;V.EffectsQuality=A;V.AntiAliasingQuality=B;V.ShadowQuality=B;V.PostProcessQuality=B;V.FoliageQuality=B;V.ShadingQuality=B;
	if(auto*Gs=GEngine?GEngine->GetGameUserSettings():nullptr){Gs->SetViewDistanceQuality(A);Gs->SetGlobalIlluminationQuality(A);Gs->SetReflectionQuality(A);Gs->SetTextureQuality(A);Gs->SetVisualEffectQuality(A);Gs->SetAntiAliasingQuality(B);Gs->SetShadowQuality(B);Gs->SetPostProcessingQuality(B);Gs->SetFoliageQuality(B);Gs->SetShadingQuality(B);} // so that the engine does not put the old levels back
	Scalability::SetQualityLevels(V);if(auto*Cv=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.TranslucencyReflections.FrontLayer.Allow")))Cv->Set(PLATFORM_MAC?0:1,ECVF_SetByGameSetting); // off on Mac: front-layer translucency reflections are a major Metal cost
}
void AUGHud::Apply(UWorld*W){UGQuality(Quality);if(auto D=W->GetAudioDevice())D->SetTransientPrimaryVolume(Vol);if(auto*V=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage")))V->Set(Render*66.7f,ECVF_SetByGameSetting);
	// the picture gives up a little sharpness before it gives up smoothness
	if(!UBot::Active()){auto Cv=[](const TCHAR*N,float X){if(auto*V=IConsoleManager::Get().FindConsoleVariable(N))V->Set(X,ECVF_SetByGameSetting);};Cv(TEXT("r.DynamicRes.MaxScreenPercentage"),Render*66.7f);Cv(TEXT("r.DynamicRes.MinScreenPercentage"),FMath::Max(40.f,Render*36.f));Cv(TEXT("r.DynamicRes.FrameTimeBudget"),15.6f);Cv(TEXT("r.DynamicRes.OperationMode"),2);}
	if(auto*V=IConsoleManager::Get().FindConsoleVariable(TEXT("UG.SoftSpiders")))V->Set(Gentle?1:0,ECVF_SetByGameSetting);}
void AUGHud::BeginPlay()
{
	Super::BeginPlay();LoadSettings();const bool Bot=UBot::Active();Page=(Bot||bStraightIn)?Play:Title;bStraightIn=false;Fade=Bot?0:1.4f;
	auto Wd=SNew(SUGHud,this);W=Wd;if(GEngine&&GEngine->GameViewport)GEngine->GameViewport->AddViewportWidgetContent(Wd,10);
	auto Lp=[&](const TCHAR*N,float V)->UAudioComponent*{auto*S=LoadObject<USoundWave>(nullptr,*FString::Printf(TEXT("/Game/Audio/%s.%s"),N,N),nullptr,LOAD_NoWarn|LOAD_Quiet);if(!S)return nullptr;S->bLooping=true;auto*C=UGameplayStatics::SpawnSound2D(this,S,V,1,0,nullptr,true,false);if(C)C->bIsUISound=true;return C;};
	Music=Lp(TEXT("music_explore_loop"),.20f);Bloom=Lp(TEXT("music_bloom_loop"),.001f);Amb=Lp(TEXT("amb_glasshouse_loop"),.16f);Under=Lp(TEXT("amb_underworks_loop"),.001f);Apply(GetWorld());
}
void AUGHud::EndPlay(const EEndPlayReason::Type R){if(W&&GEngine&&GEngine->GameViewport)GEngine->GameViewport->RemoveViewportWidgetContent(W.ToSharedRef());W.Reset();Super::EndPlay(R);}
TArray<FString> AUGHud::Rows() const{switch(Page){case Title:return{TEXT("Let's go!"),TEXT("Settings"),TEXT("Quit")};case Pause:return{TEXT("Back to it!"),TEXT("Settings"),TEXT("Put everything back  (F5)"),TEXT("Start over"),TEXT("Quit")};case Settings:return{TEXT("Mouse speed"),TEXT("Invert look"),TEXT("Volume"),TEXT("Sharpness"),TEXT("Hints"),TEXT("Fluffy spiders"),TEXT("Window"),TEXT("V-sync"),TEXT("Quality"),TEXT("Background blur"),TEXT("Motion blur"),TEXT("Back")};case Confirm:return{TEXT("No, keep playing"),TEXT("Yes, from the beginning")};default:return{};}}
FString AUGHud::Value(int32 R) const{if(Page!=Settings)return TEXT("");switch(R){case 0:return FString::Printf(TEXT("%.2f"),Sens);case 1:return InvertY?TEXT("On"):TEXT("Off");case 2:return FString::Printf(TEXT("%d%%"),FMath::RoundToInt(Vol*100));case 3:return Render<.9f?TEXT("Faster"):Render>1.1f?TEXT("Sharpest"):TEXT("Balanced");case 4:return Hints?TEXT("On"):TEXT("Off");case 5:return Gentle?TEXT("On"):TEXT("Off");case 6:if(auto*Gs=GEngine->GetGameUserSettings())return Gs->GetFullscreenMode()==EWindowMode::Windowed?TEXT("Windowed"):TEXT("Fullscreen");break;case 7:if(auto*Gs=GEngine->GetGameUserSettings())return Gs->IsVSyncEnabled()?TEXT("On"):TEXT("Off");break;case 8:return Quality==0?TEXT("Low"):Quality==1?TEXT("Medium"):TEXT("High");case 9:return Blur<.25f?TEXT("Off"):Blur<.75f?TEXT("Gentle"):TEXT("Dreamy");case 10:return Smear?TEXT("On"):TEXT("Off");}return TEXT("");}
void AUGHud::Go(EPage P){if(P==Settings)Back=Page;Page=P;Sel=0;PageT=0;auto*PC=GetOwningPlayerController();if(PC)PC->SetPause(P==Pause||P==Confirm||(P==Settings&&Back==Pause));if(auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(this,0)))J->bInputLocked=P!=Play;}
void AUGHud::Nudge(int32 D){if(Page!=Settings)return;if(Sel==0)Sens=FMath::Clamp(Sens+D*.05f,.05f,2.f);if(Sel==1)InvertY=!InvertY;if(Sel==2)Vol=FMath::Clamp(Vol+D*.05f,0.f,1.f);if(Sel==3)Render=FMath::Clamp(Render+D*.25f,.75f,1.5f);if(Sel==4)Hints=!Hints;if(Sel==5)Gentle=!Gentle;if(Sel==8)Quality=(Quality+(D<0?2:1))%3;if(Sel==9){int b=FMath::RoundToInt(Blur*2);b=(b+(D<0?2:1))%3;Blur=b*.5f;}if(Sel==10)Smear=!Smear;auto*Gs=GEngine->GetGameUserSettings();
	if(Gs&&Sel==6){const bool Win=Gs->GetFullscreenMode()!=EWindowMode::Windowed;const FIntPoint Dk=Gs->GetDesktopResolution();Gs->SetFullscreenMode(Win?EWindowMode::Windowed:EWindowMode::WindowedFullscreen);Gs->SetScreenResolution(Win?FIntPoint(Dk.X*3/4,Dk.Y*3/4):Dk);Gs->ApplyResolutionSettings(false);Gs->ConfirmVideoMode();}
	if(Gs&&Sel==7){Gs->SetVSyncEnabled(!Gs->IsVSyncEnabled());if(auto*V=IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))V->Set(Gs->IsVSyncEnabled()?1:0,ECVF_SetByGameSetting);}
	Apply(GetWorld());SaveSettings();if(Gs)Gs->SaveSettings();} // the engine's own save stamps the file's version, without which the next start throws it away
bool AUGHud::bStraightIn=false;
// F5 puts every object back but keeps what you have done; starting over forgets that too
void AUGHud::Reset(bool bKeep)
{
	auto*S=AStory::Get(GetWorld());if(bKeep){if(S)S->Save();}else if(!UBot::Active()||UBot::Saves)IFileManager::Get().Delete(*(FPaths::ProjectSavedDir()/(UBot::Active()?TEXT("underglass_bot.ini"):TEXT("underglass.ini"))));if(S)S->bNoSave=true;
	bStraightIn=true;if(auto*PC=GetOwningPlayerController())PC->SetPause(false);UGameplayStatics::OpenLevel(this,*UGameplayStatics::GetCurrentLevelName(this));
}
// F8: a picture and a line saying where and when, for talking about it later
void AUGHud::Mark()
{
	auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(this,0));if(!J)return;const FString D=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("Moments")),N=FDateTime::Now().ToString(TEXT("%m-%d_%H-%M-%S"));FScreenshotRequest::RequestScreenshot(D/(N+TEXT(".png")),true,false);
	auto*S=AStory::Get(GetWorld());const FVector P=J->Com();FFileHelper::SaveStringToFile(FString::Printf(TEXT("%s  at %.0f %.0f %.0f  size %.2f  view %.0f %.0f  speed %.0f  %.0f fps  played %.0f s\r\n"),*N,P.X,P.Y,P.Z,J->Size,J->View.X,J->View.Y,J->Vel().Size(),1/FMath::Max(.001f,FApp::GetDeltaTime()),S?S->Play:0.f),*(D/TEXT("moments.txt")),FFileHelper::EEncodingOptions::AutoDetect,&IFileManager::Get(),FILEWRITE_Append);if(S)S->Say(TEXT(""),TEXT("Marked. The picture is in Saved/Moments."),2.5f);
}
void AUGHud::Choose()
{
	auto*PC=GetOwningPlayerController();if(Page==Title){if(Sel==0)Go(Play);else if(Sel==1)Go(Settings);else PC->ConsoleCommand("quit");}
	else if(Page==Pause){if(Sel==0)Go(Play);else if(Sel==1)Go(Settings);else if(Sel==2)Reset(true);else if(Sel==3)Go(Confirm);else PC->ConsoleCommand("quit");}
	else if(Page==Settings){if(Sel==Rows().Num()-1)Go(Back);else Nudge(1);}else if(Page==Confirm){if(Sel==0)Go(Play);else Reset(false);}
}
void AUGHud::Tick(float Dt)
{
	Super::Tick(Dt);PageT+=Dt;Fade-=Dt*.8f;auto*PC=GetOwningPlayerController();if(!PC)return;auto P=[&](FKey K){return PC->WasInputKeyJustPressed(K);};
	if(Page==Play&&P(EKeys::F5)){Reset(true);return;}if(P(EKeys::F8))Mark();
	if(Page==Play){if(P(EKeys::Escape)||P(EKeys::Gamepad_Special_Right))Go(Pause);}
	else{if(PageT<.12f)return;const int n=Rows().Num();if(P(EKeys::Down)||P(EKeys::S)||P(EKeys::MouseScrollDown)||P(EKeys::Gamepad_DPad_Down))Sel=(Sel+1)%n;if(P(EKeys::Up)||P(EKeys::W)||P(EKeys::MouseScrollUp)||P(EKeys::Gamepad_DPad_Up))Sel=(Sel+n-1)%n;if(P(EKeys::Left)||P(EKeys::A)||P(EKeys::Gamepad_DPad_Left))Nudge(-1);if(P(EKeys::Right)||P(EKeys::D)||P(EKeys::Gamepad_DPad_Right))Nudge(1);
		if(P(EKeys::Escape)||P(EKeys::Gamepad_FaceButton_Right)){if(Page==Settings)Go(Back);else if(Page!=Title)Go(Play);}else if(P(EKeys::Enter)||P(EKeys::SpaceBar)||P(EKeys::LeftMouseButton)||P(EKeys::Gamepad_FaceButton_Bottom))Choose();}
	auto*J=Cast<AJelly>(UGameplayStatics::GetPlayerPawn(this,0));auto*S=AStory::Get(GetWorld());if(J&&S){const float u=FMath::Clamp((-250.f-(float)J->Com().Z)/500.f,0.f,1.f)*(FMath::Abs(J->Com().Y)<1700&&FMath::Abs(J->Com().X)<3400?1:0);if(Amb)Amb->SetVolumeMultiplier(.16f*(1-.8f*u)+.001f);if(Under)Under->SetVolumeMultiplier(.18f*u+.001f);if(Music)Music->SetVolumeMultiplier(.20f*(1-S->Life)+.001f);if(Bloom)Bloom->SetVolumeMultiplier(.22f*S->Life+.001f);}
	{const bool Ask=PC->IsInputKeyDown(EKeys::Tab)||PC->IsInputKeyDown(EKeys::Gamepad_Special_Left);if(Ask||GoalA<=.02f)bAsk=Ask;if(S)GoalA=FMath::FInterpConstantTo(GoalA,Page==Play&&(S->GoalT>0||Ask)?1.f:0.f,Dt,4);}
	if(J&&Page==Title){J->bInputLocked=true;J->View.X+=Dt*3.2f;}
}
