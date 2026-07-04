#include "Building_Roof.h"
#include "Components/SplineComponent.h"
#include "ProceduralMeshComponent.h"

namespace
{
	double Cross2(const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		return (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X);
	}

	bool PointInTri(const FVector2D& P, const FVector2D& A, const FVector2D& B, const FVector2D& C)
	{
		const double D1 = Cross2(P, A, B);
		const double D2 = Cross2(P, B, C);
		const double D3 = Cross2(P, C, A);
		const bool bNeg = (D1 < 0) || (D2 < 0) || (D3 < 0);
		const bool bPos = (D1 > 0) || (D2 > 0) || (D3 > 0);
		return !(bNeg && bPos); // inside (or on edge) if all same sign
	}

	/** Ear-clipping triangulation of a simple polygon (XY). Outputs triangle indices into Poly (CCW). */
	void EarClip(const TArray<FVector2D>& Poly, TArray<int32>& OutTris)
	{
		const int32 N = Poly.Num();
		if (N < 3) { return; }

		// Work on an index list, ordered CCW (positive signed area).
		double Area = 0.0;
		for (int32 i = 0; i < N; ++i)
		{
			const FVector2D& A = Poly[i];
			const FVector2D& B = Poly[(i + 1) % N];
			Area += A.X * B.Y - B.X * A.Y;
		}
		TArray<int32> V;
		V.Reserve(N);
		if (Area < 0.0) { for (int32 i = N - 1; i >= 0; --i) { V.Add(i); } }
		else            { for (int32 i = 0; i < N; ++i)     { V.Add(i); } }

		int32 Guard = 0;
		while (V.Num() > 2 && Guard++ < N * N)
		{
			bool bClipped = false;
			const int32 M = V.Num();
			for (int32 i = 0; i < M; ++i)
			{
				const int32 I0 = V[(i + M - 1) % M];
				const int32 I1 = V[i];
				const int32 I2 = V[(i + 1) % M];
				const FVector2D& A = Poly[I0];
				const FVector2D& B = Poly[I1];
				const FVector2D& C = Poly[I2];

				if (Cross2(A, B, C) <= 0.0) { continue; } // reflex/degenerate (convex is > 0 for CCW)

				bool bEar = true;
				for (int32 j = 0; j < M; ++j)
				{
					const int32 Vj = V[j];
					if (Vj == I0 || Vj == I1 || Vj == I2) { continue; }
					if (PointInTri(Poly[Vj], A, B, C)) { bEar = false; break; }
				}
				if (!bEar) { continue; }

				OutTris.Add(I0);
				OutTris.Add(I1);
				OutTris.Add(I2);
				V.RemoveAt(i);
				bClipped = true;
				break;
			}
			if (!bClipped) { break; } // bad/self-intersecting polygon: stop rather than loop forever
		}
	}
}

ABuilding_Roof::ABuilding_Roof()
{
	CapMesh = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("CapMesh"));
	CapMesh->SetupAttachment(RootComponent); // RootComponent is the Spline (set in the base ctor)
}

void ABuilding_Roof::BuildCap()
{
	if (!CapMesh || !Spline)
	{
		return;
	}
	CapMesh->ClearAllMeshSections();

	const int32 N = Spline->GetNumberOfSplinePoints();
	if (N < 3)
	{
		return;
	}

	// Local-space outline. The cap is flat, so triangulate in XY; keep each point's Z for the verts.
	TArray<FVector> Verts;
	TArray<FVector2D> Poly;
	Verts.Reserve(N);
	Poly.Reserve(N);
	for (int32 i = 0; i < N; ++i)
	{
		const FVector P = Spline->GetLocationAtSplinePoint(i, ESplineCoordinateSpace::Local);
		Verts.Add(P);
		Poly.Add(FVector2D(P.X, P.Y));
	}

	TArray<int32> Tris;
	EarClip(Poly, Tris);
	if (Tris.Num() == 0)
	{
		return;
	}

	if (bFlipFacing)
	{
		// Swap winding only (which side renders); the normal stays up.
		for (int32 t = 0; t + 2 < Tris.Num(); t += 3) { Swap(Tris[t + 1], Tris[t + 2]); }
	}

	TArray<FVector> Normals;
	TArray<FVector2D> UVs;
	Normals.Init(FVector(0, 0, 1), N); // always point up
	UVs.Reserve(N);
	for (const FVector2D& P : Poly)
	{
		UVs.Add(P * 0.01f); // 1 UV unit per metre; tweak in your material
	}

	const TArray<FColor> Colors;
	const TArray<FProcMeshTangent> Tangents;
	CapMesh->CreateMeshSection(0, Verts, Tris, Normals, UVs, Colors, Tangents, /*bCreateCollision=*/true);

	if (Material)
	{
		CapMesh->SetMaterial(0, Material);
	}
}

void ABuilding_Roof::BuildCapFromTriangles(const TArray<FVector>& Verts, const TArray<int32>& Tris)
{
	if (!CapMesh)
	{
		return;
	}
	CapMesh->ClearAllMeshSections();
	if (Verts.Num() < 3 || Tris.Num() < 3)
	{
		return;
	}

	// The constrained-Delaunay triangles come out wound so the cap faces DOWN; reverse them so it faces up
	// by default. bFlipFacing flips it back (leaves them as CDT produced).
	TArray<int32> UseTris = Tris;
	if (!bFlipFacing)
	{
		for (int32 t = 0; t + 2 < UseTris.Num(); t += 3) { Swap(UseTris[t + 1], UseTris[t + 2]); }
	}

	TArray<FVector> Normals;
	Normals.Init(FVector(0, 0, 1), Verts.Num()); // flat cap, always up
	TArray<FVector2D> UVs;
	UVs.Reserve(Verts.Num());
	for (const FVector& V : Verts)
	{
		UVs.Add(FVector2D(V.X, V.Y) * 0.01f);
	}

	const TArray<FColor> Colors;
	const TArray<FProcMeshTangent> Tangents;
	CapMesh->CreateMeshSection(0, Verts, UseTris, Normals, UVs, Colors, Tangents, /*bCreateCollision=*/true);

	if (Material)
	{
		CapMesh->SetMaterial(0, Material);
	}
}

void ABuilding_Roof::Generate_Implementation()
{
	BuildCap();
}
