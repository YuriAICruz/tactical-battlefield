#pragma once
#include "Core/HeightMap.h"
#include <vector>

enum class ELandformShape : uint8
{
	Ellipse, // a circle when both radii are equal
	Rectangle,
	Polygon, // custom outline in `points`
	Ridge, // along the line in `points`, radiusX wide on each side
	Stamp // fixed corner values: what merging and splitting produce; its position is its top
};

// How the height falls from the flat top to the outline.
enum class ELandformProfile : uint8
{
	Cone, // straight
	Smooth, // eased at top and foot
	Dome,
	Cliff // no slope: a wall at the outline
};

// What a corner gets where landforms overlap.
enum class ELandformCombine : uint8
{
	Add,
	Strongest, // the one furthest from flat
	Latest // the last added one that reaches the corner
};

struct FLandformPoint
{
	float x = 0.0f;
	float y = 0.0f;
};

struct FStampCorner
{
	int32 x = 0; // relative to the landform position
	int32 y = 0;
	float steps = 0.0f;
};

// A hill (positive height), valley or basin (negative), cliff or ridge. Positions are in corner coordinates;
// `points` and the peak are relative to the position and turn with it.
struct FLandform
{
	int32 id = 0; // > 0
	ELandformShape shape = ELandformShape::Ellipse;
	ELandformProfile profile = ELandformProfile::Cone;
	float x = 0.0f;
	float y = 0.0f;
	float radiusX = 1.0f;
	float radiusY = 1.0f;
	float rotation = 0.0f; // degrees
	float height = 1.0f; // height steps at the top
	float plateau = 0.0f; // 0..<1: how much of the way out stays flat
	float peakX = 0.0f; // the top, anywhere inside the outline (not used by Ridge and Stamp)
	float peakY = 0.0f;
	std::vector<FLandformPoint> points;
	std::vector<FStampCorner> stamp;
	float stampHeight = 0.0f; // Stamp: the height the values were taken at
};

// A base height map plus landforms. The base is never changed, so removing a landform restores it exactly.
class GRID_API FLandscape
{
public:
	using FCoord = FHeightMap::FCoord;

	explicit FLandscape(const FHeightMap& base);

	const FHeightMap& GetBase() const { return mBase; }
	void SetCombine(ELandformCombine combine) { mCombine = combine; }
	ELandformCombine GetCombine() const { return mCombine; }
	const std::vector<FLandform>& GetLandforms() const { return mForms; } // in the order added
	const FLandform* Find(int32 id) const; // valid until the next change

	static bool IsValid(const FLandform& form);
	bool Add(const FLandform& form); // false for a bad record or a used id
	bool Update(const FLandform& form); // replaces the one with this id: size, height, slope, shape
	bool MoveTo(int32 id, float x, float y);
	bool Rotate(int32 id, float degrees); // sets the rotation
	bool Remove(int32 id);

	// Two or more landforms become one stamp with the same result. `newId` may be one of them. Under Latest they
	// must be next to each other in the order added.
	bool Merge(const std::vector<int32>& ids, int32 newId);
	// The corners of `cells` move from landform `id` into a new one. Both parts must keep something.
	bool Split(int32 id, const std::vector<FCoord>& cells, int32 newId);

	// Height steps the landform gives a corner.
	static float Evaluate(const FLandform& form, int32 cornerX, int32 cornerY);
	FHeightMap Compose() const; // base + landforms, saturated to the step limits

private:
	float Combined(const std::vector<const FLandform*>& forms, int32 x, int32 y) const;
	void Apply(float& total, float value) const; // one more landform by the combine rule
	static void Bounds(const FLandform& form, int32& x0, int32& y0, int32& x1, int32& y1); // corners it can reach
	std::vector<FStampCorner> Stamp(const std::vector<const FLandform*>& forms, int32 originX, int32 originY) const;

	FHeightMap mBase;
	std::vector<FLandform> mForms;
	ELandformCombine mCombine = ELandformCombine::Add;
};
