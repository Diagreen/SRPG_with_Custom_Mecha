#include "Production/ResourceInventoryComponent.h"

void UResourceInventoryComponent::BeginPlay()
{
	Super::BeginPlay();
	Stock.Reset();
	TryExchange({}, StartingStock);
}

int32 UResourceInventoryComponent::GetStock(FName Resource) const
{
	return Stock.FindRef(Resource);
}

bool UResourceInventoryComponent::CanExchange(const TMap<FName, int32>& Inputs, const TMap<FName, int32>& Outputs) const
{
	TMap<FName, int32> Candidate;
	return BuildExchange(Inputs, Outputs, Candidate);
}

bool UResourceInventoryComponent::RestoreStock(const TMap<FName, int32>& Snapshot)
{
	for (const TPair<FName, int32>& Entry : Snapshot)
	{
		if (Entry.Key.IsNone() || Entry.Value <= 0)
		{
			return false;
		}
	}
	Stock = Snapshot;
	OnStockChanged.Broadcast();
	return true;
}

bool UResourceInventoryComponent::TryExchange(const TMap<FName, int32>& Inputs, const TMap<FName, int32>& Outputs)
{
	TMap<FName, int32> Candidate;
	if (!BuildExchange(Inputs, Outputs, Candidate))
	{
		return false;
	}
	Stock = MoveTemp(Candidate);
	OnStockChanged.Broadcast();
	return true;
}

bool UResourceInventoryComponent::BuildExchange(const TMap<FName, int32>& Inputs, const TMap<FName, int32>& Outputs,
	TMap<FName, int32>& Result) const
{
	Result = Stock;
	for (const TPair<FName, int32>& Input : Inputs)
	{
		const int32 Available = Result.FindRef(Input.Key);
		if (Input.Key.IsNone() || Input.Value <= 0 || Available < Input.Value)
		{
			return false;
		}
		if (Available == Input.Value)
		{
			Result.Remove(Input.Key);
		}
		else
		{
			Result[Input.Key] = Available - Input.Value;
		}
	}
	for (const TPair<FName, int32>& Output : Outputs)
	{
		const int32 Available = Result.FindRef(Output.Key);
		if (Output.Key.IsNone() || Output.Value <= 0 || Output.Value > MAX_int32 - Available)
		{
			return false;
		}
		Result.Add(Output.Key, Available + Output.Value);
	}
	return true;
}
