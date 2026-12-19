#include "Machines/DNIPowerSubsystem.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Machines/DNIMachineLinks.h"
#include "Player/DNIArt.h"
#include "Save/DNISaveFormat.h"

#define LOCTEXT_NAMESPACE "DNIPower"

namespace
{
	TAutoConsoleVariable<int32> CVarPowerDebug(TEXT("dni.Machines.Debug"), 0,
		TEXT("1: draw power networks, links and watts in the world. 2: also every node's reach."));

	constexpr double CableRadius = 1.6;
	constexpr int32 CableSegments = 10;

	/** Buckets the size of a pylon's reach: a neighbour within reach is always in the 3 x 3 buckets around. */
	FIntPoint BucketOf(const FVector& At)
	{
		return FIntPoint(FMath::FloorToInt32(At.X / UDNIPowerSubsystem::PylonRange), FMath::FloorToInt32(At.Y / UDNIPowerSubsystem::PylonRange));
	}

	int32 FindRoot(TArray<int32>& Parent, int32 I)
	{
		while (Parent[I] != I)
		{
			Parent[I] = Parent[Parent[I]];
			I = Parent[I];
		}
		return I;
	}

	bool IsHub(EDNIPowerRole Role)
	{
		return Role == EDNIPowerRole::Generator || Role == EDNIPowerRole::Storage;
	}
}

// ------------------------------------------------------------------------------------------------------------------------- cables

ADNIPowerCables::ADNIPowerCables()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	const auto Make = [this](const TCHAR* Name)
	{
		UInstancedStaticMeshComponent* Ism = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
		Ism->SetupAttachment(RootComponent);
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetCanEverAffectNavigation(false);
		Ism->SetCastShadow(true);
		Ism->bCastDynamicShadow = true;
		return Ism;
	};
	Dead = Make(TEXT("Dead"));
	Live = Make(TEXT("Live"));
}

void ADNIPowerCables::BeginPlay()
{
	Super::BeginPlay();
	UStaticMesh* Rope = DNIArt::Mesh(TEXT("SM_Mac_CableSegment"));
	if (!Rope)
	{
		Rope = DNIArt::Shape(TEXT("Cylinder"));
	}
	UMaterialInterface* Copper = DNIArt::Material(TEXT("M_Mac_Cable"));
	if (!Copper)
	{
		Copper = DNIArt::Material(TEXT("M_Fac_Strip"));
	}
	for (UInstancedStaticMeshComponent* Ism : { Dead.Get(), Live.Get() })
	{
		DNIArt::SetMesh(Ism, Rope);
		if (Copper)
		{
			Ism->SetMaterial(0, Copper);
		}
	}
	// M_Fac_Strip: Power 0 plain copper, 1 warm with a slow ripple. The live cable glows faintly, not brightly.
	Dead->SetCustomPrimitiveDataFloat(0, 0.f);
	Live->SetCustomPrimitiveDataFloat(0, 0.45f);
}

void ADNIPowerCables::Sag(const FVector& A, const FVector& B, int32 Segments, TArray<FVector>& Out)
{
	// A parabola is close enough to a catenary at this sag: 4% of the span, at least 8 cm, deepest in the middle.
	const double Span = FVector::Dist2D(A, B);
	const double Depth = FMath::Max(8.0, Span * 0.04);
	Out.Reset(Segments + 1);
	for (int32 I = 0; I <= Segments; ++I)
	{
		const double T = double(I) / Segments;
		Out.Add(FMath::Lerp(A, B, T) - FVector(0.0, 0.0, 4.0 * Depth * T * (1.0 - T)));
	}
}

void ADNIPowerCables::Draw(const TArray<FCable>& Cables)
{
	TArray<FTransform> DeadParts;
	TArray<FTransform> LiveParts;
	TArray<FVector> Points;
	for (const FCable& Cable : Cables)
	{
		Sag(Cable.A, Cable.B, CableSegments, Points);
		TArray<FTransform>& Parts = Cable.bLive ? LiveParts : DeadParts;
		for (int32 I = 0; I + 1 < Points.Num(); ++I)
		{
			const FVector From = Points[I];
			const FVector To = Points[I + 1];
			const FVector Along = To - From;
			const double Length = Along.Size();
			if (Length < 0.1)
			{
				continue;
			}
			// The engine cylinder is 100 tall along Z and 100 across, centred: stretch it along the piece, a little long so joints close.
			const FQuat Turn = FQuat::FindBetweenNormals(FVector::UpVector, Along / Length);
			Parts.Add(FTransform(Turn, (From + To) * 0.5, FVector(CableRadius * 2.0 / 100.0, CableRadius * 2.0 / 100.0, (Length + 1.0) / 100.0)));
		}
	}
	Dead->ClearInstances();
	Live->ClearInstances();
	Dead->AddInstances(DeadParts, false, true);
	Live->AddInstances(LiveParts, false, true);
}

// ------------------------------------------------------------------------------------------------------------------------- subsystem

UDNIPowerSubsystem* UDNIPowerSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDNIPowerSubsystem>() : nullptr;
}

bool UDNIPowerSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UDNIPowerSubsystem::Deinitialize()
{
	Nodes.Reset();
	Links.Reset();
	Nets.Reset();
	Cables = nullptr;
	Super::Deinitialize();
}

TStatId UDNIPowerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDNIPowerSubsystem, STATGROUP_Tickables);
}

void UDNIPowerSubsystem::Register(UDNIPowerComponent* Node)
{
	if (Node && !Nodes.Contains(Node))
	{
		Nodes.Add(Node);
		bDirty = true;
	}
}

void UDNIPowerSubsystem::Unregister(UDNIPowerComponent* Node)
{
	if (Nodes.Remove(Node) > 0)
	{
		Node->NetworkId = INDEX_NONE;
		Node->bLinked = false;
		Node->Factor = 0.f;
		bDirty = true;
	}
}

FVector UDNIPowerSubsystem::SocketOf(int32 Node) const
{
	const UDNIPowerComponent* Component = Nodes[Node].Get();
	return Component ? Component->GetComponentLocation() : FVector::ZeroVector;
}

void UDNIPowerSubsystem::Rebuild()
{
	const double Started = FPlatformTime::Seconds();
	bDirty = false;
	bCablesDirty = true;
	Nodes.RemoveAll([](const TWeakObjectPtr<UDNIPowerComponent>& Node) { return !Node.IsValid(); });
	Links.Reset();

	const int32 Count = Nodes.Num();
	TArray<FVector> At;
	At.SetNum(Count);
	TMultiMap<FIntPoint, int32> Buckets;
	for (int32 I = 0; I < Count; ++I)
	{
		At[I] = SocketOf(I);
		Buckets.Add(BucketOf(At[I]), I);
	}
	const auto ForNear = [&](int32 I, TFunctionRef<void(int32)> Visit)
	{
		const FIntPoint Home = BucketOf(At[I]);
		TArray<int32, TInlineAllocator<32>> Found;
		for (int32 DX = -1; DX <= 1; ++DX)
		{
			for (int32 DY = -1; DY <= 1; ++DY)
			{
				Found.Reset();
				Buckets.MultiFind(Home + FIntPoint(DX, DY), Found);
				for (int32 J : Found)
				{
					if (J != I)
					{
						Visit(J);
					}
				}
			}
		}
	};
	const auto Role = [this](int32 I) { return Nodes[I]->Role; };
	const auto Reach = [this](int32 I) { return Nodes[I]->Role == EDNIPowerRole::Pylon ? PylonRange : FMath::Max(Nodes[I]->LinkCells * 100.0, HubRange); };

	TSet<uint64> Seen;
	const auto AddLink = [&](int32 A, int32 B)
	{
		const uint64 Key = (uint64(FMath::Min(A, B)) << 32) | uint64(FMath::Max(A, B));
		if (!Seen.Contains(Key))
		{
			Seen.Add(Key);
			Links.Add({ FMath::Min(A, B), FMath::Max(A, B) });
		}
	};

	for (int32 I = 0; I < Count; ++I)
	{
		const EDNIPowerRole Mine = Role(I);
		if (Mine == EDNIPowerRole::Pylon)
		{
			// Pylon to every pylon in reach.
			ForNear(I, [&](int32 J)
			{
				if (Role(J) == EDNIPowerRole::Pylon && FVector::DistSquared(At[I], At[J]) <= FMath::Square(PylonRange))
				{
					AddLink(I, J);
				}
			});
			continue;
		}
		// Everything else: the nearest pylon in reach; failing that, the nearest generator or battery in its reach.
		int32 BestPylon = INDEX_NONE;
		double BestPylonD = TNumericLimits<double>::Max();
		int32 BestHub = INDEX_NONE;
		double BestHubD = TNumericLimits<double>::Max();
		ForNear(I, [&](int32 J)
		{
			const double D = FVector::DistSquared(At[I], At[J]);
			if (Role(J) == EDNIPowerRole::Pylon)
			{
				if (D <= FMath::Square(PylonRange) && D < BestPylonD)
				{
					BestPylon = J;
					BestPylonD = D;
				}
			}
			else if (IsHub(Role(J)))
			{
				if (D <= FMath::Square(Reach(J)) && D < BestHubD)
				{
					BestHub = J;
					BestHubD = D;
				}
				// Generators and batteries next to each other share a network.
				if (IsHub(Mine) && D <= FMath::Square(FMath::Max(Reach(I), Reach(J))))
				{
					AddLink(I, J);
				}
			}
		});
		if (BestPylon != INDEX_NONE)
		{
			AddLink(I, BestPylon);
		}
		else if (BestHub != INDEX_NONE)
		{
			AddLink(I, BestHub);
		}
	}

	// Connected groups.
	TArray<int32> Parent;
	Parent.SetNum(Count);
	for (int32 I = 0; I < Count; ++I)
	{
		Parent[I] = I;
	}
	for (const FLink& Link : Links)
	{
		const int32 RA = FindRoot(Parent, Link.A);
		const int32 RB = FindRoot(Parent, Link.B);
		if (RA != RB)
		{
			Parent[RA] = RB;
		}
	}
	TArray<bool> Linked;
	Linked.Init(false, Count);
	for (const FLink& Link : Links)
	{
		Linked[Link.A] = true;
		Linked[Link.B] = true;
	}
	TMap<int32, int32> NetOfRoot;
	TArray<bool> WasLive;
	for (const FNet& Net : Nets)
	{
		WasLive.Add(Net.bLive);
	}
	Nets.Reset();
	for (int32 I = 0; I < Count; ++I)
	{
		const int32 Root = FindRoot(Parent, I);
		int32* Net = NetOfRoot.Find(Root);
		if (!Net)
		{
			Net = &NetOfRoot.Add(Root, Nets.AddDefaulted());
		}
		Nets[*Net].Members.Add(I);
		UDNIPowerComponent* Node = Nodes[I].Get();
		Node->NetworkId = *Net;
		Node->bLinked = Linked[I];
	}
	LastRebuildMs = (FPlatformTime::Seconds() - Started) * 1000.0;
}

void UDNIPowerSubsystem::Balance(float DeltaTime)
{
	for (FNet& Net : Nets)
	{
		FDNIPowerNetInfo Info;
		Info.Nodes = Net.Members.Num();
		for (int32 I : Net.Members)
		{
			const UDNIPowerComponent* Node = Nodes[I].Get();
			if (!Node)
			{
				continue;
			}
			switch (Node->Role)
			{
			case EDNIPowerRole::Generator:
				Info.Supply += Node->Supply;
				++Info.Generators;
				break;
			case EDNIPowerRole::Consumer:
				Info.Demand += Node->Demand;
				++Info.Consumers;
				break;
			case EDNIPowerRole::Storage:
				Info.Stored += Node->Stored;
				Info.Capacity += Node->Capacity;
				++Info.Batteries;
				break;
			default:
				++Info.Pylons;
				break;
			}
		}

		// Surplus fills batteries; a shortfall drains them. Each battery moves at most its own rate.
		float Surplus = Info.Supply - Info.Demand;
		float Drained = 0.f;
		for (int32 I : Net.Members)
		{
			UDNIPowerComponent* Node = Nodes[I].Get();
			if (!Node || Node->Role != EDNIPowerRole::Storage)
			{
				continue;
			}
			Node->Flow = 0.f;
			if (Surplus > 0.f)
			{
				const float Room = (Node->Capacity - Node->Stored) / FMath::Max(DeltaTime, 1e-3f);
				const float In = FMath::Min3(Surplus, Node->MaxRate, Room);
				Node->Stored = FMath::Min(Node->Capacity, Node->Stored + In * DeltaTime);
				Node->Flow = In;
				Surplus -= In;
			}
			else if (Surplus < 0.f)
			{
				const float Have = Node->Stored / FMath::Max(DeltaTime, 1e-3f);
				const float Out = FMath::Min3(-Surplus, Node->MaxRate, Have);
				Node->Stored = FMath::Max(0.f, Node->Stored - Out * DeltaTime);
				Node->Flow = -Out;
				Surplus += Out;
				Drained += Out;
			}
			Info.Charging += Node->Flow;
		}
		Info.Stored = 0.f;
		for (int32 I : Net.Members)
		{
			if (const UDNIPowerComponent* Node = Nodes[I].Get(); Node && Node->Role == EDNIPowerRole::Storage)
			{
				Info.Stored += Node->Stored;
			}
		}
		Info.Delivered = FMath::Min(Info.Demand, Info.Supply + Drained);

		// Live: power is there to be had, from the sun now or from a battery.
		const bool bLive = Info.Supply > 0.05f || (Info.Stored > 1.f && Info.Batteries > 0);
		if (bLive != Net.bLive)
		{
			bCablesDirty = true;
		}
		Net.bLive = bLive;

		const float Share = Info.Factor();
		for (int32 I : Net.Members)
		{
			UDNIPowerComponent* Node = Nodes[I].Get();
			if (!Node)
			{
				continue;
			}
			if (Node->Role == EDNIPowerRole::Consumer)
			{
				// A lone machine with no cable has nothing, whatever it asks for.
				Node->Factor = !Node->bLinked ? 0.f : Node->Demand > 0.f ? (Info.Demand > 0.f ? Share : 0.f) : (bLive ? 1.f : 0.f);
				if (Node->bLinked && Node->Demand > 0.f && Info.Delivered <= 0.f)
				{
					Node->Factor = 0.f;
				}
			}
			else
			{
				Node->Factor = bLive ? 1.f : 0.f;
			}
		}
		Net.Info = Info;
	}
}

void UDNIPowerSubsystem::Step(float DeltaTime)
{
	const double Started = FPlatformTime::Seconds();
	if (bDirty)
	{
		Rebuild();
	}
	Balance(DeltaTime);
	if (bCablesDirty)
	{
		DrawCables();
	}
	LastStepMs = (FPlatformTime::Seconds() - Started) * 1000.0;
}

void UDNIPowerSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (DNISaveFormat::IsLoading())
	{
		return; // SAVEPERF: during a load nodes only mark the net dirty; it rebuilds once on the first tick after.
	}
	Clock += DeltaTime;
	const float Period = 1.f / StepRate;
	if (Clock >= Period || bDirty)
	{
		const float Span = FMath::Min(Clock, 0.5f);
		Clock = 0.f;
		Step(FMath::Max(Span, 1e-3f));
	}
	if (CVarPowerDebug.GetValueOnGameThread() > 0)
	{
		DrawDebug();
	}
}

void UDNIPowerSubsystem::DrawCables()
{
	bCablesDirty = false;
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	if (!Cables)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Spawn.ObjectFlags |= RF_Transient;
		Cables = World->SpawnActor<ADNIPowerCables>(FVector::ZeroVector, FRotator::ZeroRotator, Spawn);
		if (!Cables)
		{
			return;
		}
	}
	TArray<ADNIPowerCables::FCable> Draw;
	Draw.Reserve(Links.Num());
	for (const FLink& Link : Links)
	{
		const UDNIPowerComponent* A = Nodes.IsValidIndex(Link.A) ? Nodes[Link.A].Get() : nullptr;
		const UDNIPowerComponent* B = Nodes.IsValidIndex(Link.B) ? Nodes[Link.B].Get() : nullptr;
		if (!A || !B)
		{
			continue;
		}
		const bool bLive = Nets.IsValidIndex(A->NetworkId) && Nets[A->NetworkId].bLive;
		Draw.Add({ A->GetComponentLocation(), B->GetComponentLocation(), bLive });
	}
	Cables->Draw(Draw);
}

void UDNIPowerSubsystem::DrawDebug() const
{
	const UWorld* World = GetWorld();
	for (int32 N = 0; N < Nets.Num(); ++N)
	{
		const FNet& Net = Nets[N];
		const FColor Colour = Net.bLive ? FColor(255, 190, 60) : FColor(120, 120, 140);
		FVector Middle = FVector::ZeroVector;
		int32 Seen = 0;
		for (int32 I : Net.Members)
		{
			if (const UDNIPowerComponent* Node = Nodes[I].Get())
			{
				const FVector At = Node->GetComponentLocation();
				Middle += At;
				++Seen;
				DrawDebugSphere(World, At, 12.f, 8, Node->HasPower() ? FColor::Green : FColor::Red, false, -1.f, 0, 1.5f);
				if (CVarPowerDebug.GetValueOnGameThread() > 1)
				{
					const double Range = Node->Role == EDNIPowerRole::Pylon ? PylonRange : IsHub(Node->Role) ? HubRange : 0.0;
					if (Range > 0.0)
					{
						DrawDebugCircle(World, At, Range, 48, Colour, false, -1.f, 0, 1.f, FVector::ForwardVector, FVector::RightVector, false);
					}
				}
			}
		}
		if (Seen > 0)
		{
			Middle /= Seen;
			const FDNIPowerNetInfo& I = Net.Info;
			DrawDebugString(World, Middle + FVector(0, 0, 120), FString::Printf(TEXT("Net %d: %.0f W made, %.0f W asked, %.0f%% given, %.0f/%.0f J"),
				N, I.Supply, I.Demand, I.Factor() * 100.f, I.Stored, I.Capacity), nullptr, Colour, 0.f, true);
		}
	}
	for (const FLink& Link : Links)
	{
		DrawDebugLine(World, SocketOf(Link.A), SocketOf(Link.B), FColor::Cyan, false, -1.f, 0, 1.f);
	}
}

bool UDNIPowerSubsystem::GetNetInfo(int32 NetworkId, FDNIPowerNetInfo& Out) const
{
	if (!Nets.IsValidIndex(NetworkId))
	{
		return false;
	}
	Out = Nets[NetworkId].Info;
	return true;
}

bool UDNIPowerSubsystem::GetNetInfoFor(const AActor* Actor, FDNIPowerNetInfo& Out) const
{
	const UDNIPowerComponent* Node = Actor ? Actor->FindComponentByClass<UDNIPowerComponent>() : nullptr;
	return Node && Node->IsConnected() && GetNetInfo(Node->GetNetworkId(), Out);
}

FText UDNIPowerSubsystem::DescribeNetFor(const AActor* Actor) const
{
	FDNIPowerNetInfo Info;
	if (!GetNetInfoFor(Actor, Info))
	{
		return LOCTEXT("NotLinked", "Not connected: place a pylon within 8 cells, or stand it next to a generator");
	}
	FFormatNamedArguments Args;
	Args.Add(TEXT("Made"), FMath::RoundToInt32(Info.Supply));
	Args.Add(TEXT("Used"), FMath::RoundToInt32(Info.Delivered));
	Args.Add(TEXT("Asked"), FMath::RoundToInt32(Info.Demand));
	if (Info.Batteries > 0)
	{
		Args.Add(TEXT("Stored"), FMath::RoundToInt32(Info.Capacity > 0.f ? Info.Stored / Info.Capacity * 100.f : 0.f));
		return Info.Delivered + 0.5f < Info.Demand
			? FText::Format(LOCTEXT("ShortBattery", "Network: {Made} W made, {Asked} W wanted (short), batteries {Stored}%"), Args)
			: FText::Format(LOCTEXT("OkBattery", "Network: {Made} W made, {Used} W used, batteries {Stored}%"), Args);
	}
	return Info.Delivered + 0.5f < Info.Demand
		? FText::Format(LOCTEXT("Short", "Network: {Made} W made, {Asked} W wanted (short)"), Args)
		: FText::Format(LOCTEXT("Ok", "Network: {Made} W made, {Used} W used"), Args);
}

bool UDNIPowerSubsystem::PreviewLink(const FVector& SocketAt, EDNIPowerRole Role, FVector& OutOtherEnd) const
{
	double Best = TNumericLimits<double>::Max();
	bool bPylon = false;
	for (const TWeakObjectPtr<UDNIPowerComponent>& Weak : Nodes)
	{
		const UDNIPowerComponent* Node = Weak.Get();
		if (!Node)
		{
			continue;
		}
		const double D = FVector::DistSquared(SocketAt, Node->GetComponentLocation());
		if (Node->Role == EDNIPowerRole::Pylon && D <= FMath::Square(PylonRange))
		{
			if (!bPylon || D < Best)
			{
				Best = D;
				OutOtherEnd = Node->GetComponentLocation();
				bPylon = true;
			}
		}
		else if (!bPylon && Role != EDNIPowerRole::Pylon && IsHub(Node->Role) && D <= FMath::Square(HubRange) && D < Best)
		{
			Best = D;
			OutOtherEnd = Node->GetComponentLocation();
		}
	}
	return Best < TNumericLimits<double>::Max();
}

#undef LOCTEXT_NAMESPACE
