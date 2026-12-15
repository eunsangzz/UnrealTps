#include "RPGMenu.h"
#include "../Character/TPSCharacter.h"
#include "../RPG/RPGGrowthData.h"
#include "Animation/AnimSequenceBase.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

FString URPGMenuPreferences::LocalSlot()
{
#if WITH_DEV_AUTOMATION_TESTS
	FString TestSlot;
	if (FParse::Value(FCommandLine::Get(), TEXT("RPGTestSaveSlot="), TestSlot) && TestSlot.StartsWith(TEXT("RPGTest_")))
		return TestSlot + TEXT("_Preferences");
#endif
	return TEXT("RPGMenuPreferences");
}

bool URPGMenuPreferences::ReadPreview()
{
	const FString Name = LocalSlot();
	if (!UGameplayStatics::DoesSaveGameExist(Name, 0)) return true;
	const auto* Saved = Cast<URPGMenuPreferences>(UGameplayStatics::LoadGameFromSlot(Name, 0));
	return !Saved || Saved->bLivePreview;
}

bool URPGMenuPreferences::WritePreview(bool Enabled)
{
	auto* Options = NewObject<URPGMenuPreferences>();
	Options->bLivePreview = Enabled;
	return UGameplayStatics::SaveGameToSlot(Options, LocalSlot(), 0);
}

void URPGMenuWidget::UpdatePreview(const FRPGCharacterSlot& Build)
{
	if (!bLivePreview || !bRoster || bSettings || bPausedGame || !FApp::CanEverRender() || !GetWorld()) return;
	const auto* Defaults = GetDefault<ATPSCharacter>();
	const auto& Bow = Defaults->ArcherClips();
	USkeletalMesh* Mesh = Build.bArcher ? Bow.Mesh.Get() : Defaults->GetMesh()->GetSkeletalMeshAsset();
	UAnimSequenceBase* Idle = Build.bArcher ? Bow.Idle.Get() : Defaults->GetIdleClip();
	if (!Mesh || !Idle || Idle->GetSkeleton()!=Mesh->GetSkeleton()) { RemovePreview(); return; }
	if (!IsValid(Stage))
	{
		auto* Composite = LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/RPG/UI/Menu/M_RosterCharacter.M_RosterCharacter"));
		if (!Composite) return;
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		Stage = GetWorld()->SpawnActor<AActor>(Params);
		if (!Stage) return;
		Stage->SetActorEnableCollision(false);
		auto* Root = NewObject<USceneComponent>(Stage);
		Stage->SetRootComponent(Root);
		Root->RegisterComponent();
		Stage->SetActorLocation(FVector(0,0,-15000));
		Model = NewObject<USkeletalMeshComponent>(Stage);
		Model->SetupAttachment(Root);
		Model->SetCanEverAffectNavigation(false);
		Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Model->SetVisibleInSceneCaptureOnly(true);
		Model->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Model->RegisterComponent();

		auto Light = [&](FVector Offset, FLinearColor Color, float Intensity)
		{
			auto* Lamp = NewObject<UPointLightComponent>(Stage);
			Lamp->SetupAttachment(Root);
			Lamp->SetRelativeLocation(Offset);
			Lamp->SetLightColor(Color);
			Lamp->SetIntensity(Intensity);
			Lamp->SetAttenuationRadius(670.f);
			Lamp->SetCastShadows(false);
			Lamp->RegisterComponent();
		};
		Light({125,190,245},{1.f,.84f,.68f},18000.f);
		Light({-160,130,115},{.54f,.75f,1.f},8500.f);
		Light({-70,-125,212},{.76f,.87f,1.f},26000.f);

		auto* Target = NewObject<UTextureRenderTarget2D>(Stage);
		Target->ClearColor = FLinearColor(0,0,0,1);
		Target->RenderTargetFormat = RTF_RGBA16f;
		Target->InitAutoFormat(800,800);
		auto* Material = UMaterialInstanceDynamic::Create(Composite,this);
		Material->SetTextureParameterValue(TEXT("Character"),Target);
		LivePortrait.SetResourceObject(Material);
		LivePortrait.DrawAs = ESlateBrushDrawType::Image;
		LivePortrait.SetImageSize(FVector2D(475,475));
		Capture = NewObject<USceneCaptureComponent2D>(Stage);
		Capture->SetupAttachment(Root);
		Capture->SetRelativeLocation(FVector(0,350,96));
		Capture->SetRelativeRotation(FRotator(-1.4,-90,0));
		Capture->FOVAngle = 34.6f;
		Capture->CaptureSource = SCS_SceneColorHDR;
		Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
		Capture->ShowOnlyComponent(Model);
		Capture->TextureTarget = Target;
		Capture->bCaptureEveryFrame = true;
		Capture->bCaptureOnMovement = false;
		Capture->RegisterComponent();
	}
	if (Model->GetSkeletalMeshAsset() == Mesh) return;
	Model->Stop();
	Model->EmptyOverrideMaterials();
	Model->SetSkeletalMeshAsset(Mesh);
	if (Build.bArcher) Bow.ApplyOutfit(Model);
	ModelYaw = 0;
	Turn(0);
	Model->PlayAnimation(Idle,true);
}

void URPGMenuWidget::Turn(float Degrees)
{
	if (!IsValid(Model)) return;
	ModelYaw = FRotator::NormalizeAxis(ModelYaw+Degrees);
	Model->SetRelativeRotation(FRotator(0,ModelYaw,0));
}

void URPGMenuWidget::RemovePreview()
{
	if (IsValid(Capture))
	{
		Capture->bCaptureEveryFrame = false;
		Capture->TextureTarget = nullptr;
		Capture->UnregisterComponent();
	}
	LivePortrait.SetResourceObject(nullptr);
	if (IsValid(Stage)) Stage->Destroy();
	Model = nullptr;
	Capture = nullptr;
	Stage = nullptr;
}

void URPGMenuWidget::NativeDestruct()
{
	RemovePreview();
	Super::NativeDestruct();
}
