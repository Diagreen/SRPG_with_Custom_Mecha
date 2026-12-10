#include "Assembly/PartDefinition.h"

FPrimaryAssetId UPartDefinition::GetPrimaryAssetId() const
{
	return PartId.IsNone() ? FPrimaryAssetId() : FPrimaryAssetId(TEXT("Part"), PartId);
}
