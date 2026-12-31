// Layers, floors and links of FBattlefield.
#include "Spatial/Battlefield.h"
#include "Spatial/BattlefieldState.h"
#include <algorithm>
#include <cmath>

int32 FBattlefield::AddLayer(const FLayerConfig& config)
{
	if (!std::isfinite(config.baseHeight))
	{
		return -1;
	}
	FState::FLayer layer(GetWidth(), GetHeight());
	layer.name = config.name;
	layer.kind = config.kind;
	layer.baseHeight = config.baseHeight;
	layer.surface.assign(layer.surface.size(), false);
	for (const FCoord& cell : config.surface)
	{
		if (!layer.grid.IsValid(cell))
		{
			return -1;
		}
		layer.surface[layer.Index(cell.x, cell.y)] = true;
	}
	int32 index = GetLayerCount();
	if (mState->freeLayers.empty())
	{
		mState->layers.push_back(layer);
	}
	else
	{
		index = *mState->freeLayers.begin();
		mState->freeLayers.erase(mState->freeLayers.begin());
		mState->ReplaceLayer(index, layer);
	}
	Publish(EBattlefieldChange::Layer, 0, {index, 0, 0});
	return index;
}

ELayerKind FBattlefield::GetLayerKind(int32 layer) const
{
	return layer >= 0 && layer < GetLayerCount() ? mState->layers[layer].kind : ELayerKind::Ground;
}

std::string FBattlefield::GetLayerName(int32 layer) const
{
	return layer >= 0 && layer < GetLayerCount() ? mState->layers[layer].name : std::string{};
}

bool FBattlefield::HasSurface(const FSpot& spot) const
{
	if (!IsValid(spot))
	{
		return false;
	}
	const FState::FLayer& layer = mState->layers[spot.layer];
	return layer.surface[layer.Index(spot.x, spot.y)];
}

bool FBattlefield::IsOpenGround(const FSpot& spot) const
{
	return HasSurface(spot) && !mState->layers[spot.layer].grid.TryGetTile(spot.x, spot.y)->IsWeightBlocked();
}

bool FBattlefield::SetSurface(const FSpot& spot, bool present)
{
	if (!IsValid(spot) ||
		(!present && (GetUnitAt(spot) != 0 || GetReservation(spot) != 0 || !GetObjectsAt(spot).empty())))
	{
		return false;
	}
	// Floor under a foundation or at the end of a ramp stays until that is removed.
	if (!present && (IsFounded(spot) || std::ranges::any_of(mState->ramps, [&](const auto& entry)
	{
		return entry.second.from == spot || entry.second.to == spot;
	})))
	{
		return false;
	}
	FState::FLayer& layer = mState->layers[spot.layer];
	layer.surface[layer.Index(spot.x, spot.y)] = present;
	if (!present)
	{
		std::erase_if(mState->links, [&](const FLayerLink& link) { return link.from == spot || link.to == spot; });
		mState->IndexLinks();
	}
	Publish(EBattlefieldChange::Layer, 0, spot);
	return true;
}

std::vector<FSurface> FBattlefield::GetSurfacesAt(int32 x, int32 y) const
{
	std::vector<FSurface> surfaces;
	for (int32 index = 0; index < GetLayerCount(); ++index)
	{
		if (HasSurface({index, x, y}))
		{
			surfaces.push_back({index, mState->layers[index].kind, GetElevation({index, x, y})});
		}
	}
	std::ranges::stable_sort(surfaces, {}, &FSurface::height);
	return surfaces;
}

bool FBattlefield::AddLink(const FLayerLink& link)
{
	if (!HasSurface(link.from) || !HasSurface(link.to) || link.from == link.to || !(link.cost > 0.0f) ||
		!std::isfinite(link.cost))
	{
		return false;
	}
	// A ramp's link belongs to the ramp until the ramp is removed.
	if (std::ranges::any_of(mState->ramps, [&](const auto& entry)
	{
		const FRamp& ramp = entry.second;
		return (link.from == ramp.from && link.to == ramp.to) || (link.from == ramp.to && link.to == ramp.from);
	}))
	{
		return false;
	}
	RemoveLink(link.from, link.to);
	mState->links.push_back(link);
	mState->IndexLinks();
	Publish(EBattlefieldChange::Layer, 0, link.from);
	return true;
}

bool FBattlefield::RemoveLink(const FSpot& from, const FSpot& to)
{
	const size_t removed = std::erase_if(mState->links, [&](const FLayerLink& link)
	{
		return link.from == from && link.to == to;
	});
	if (removed == 0)
	{
		return false;
	}
	mState->IndexLinks();
	Publish(EBattlefieldChange::Layer, 0, from);
	return true;
}

const std::vector<FLayerLink>& FBattlefield::GetLinks() const
{
	return mState->links;
}
