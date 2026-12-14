#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SimEditorScripting.generated.h"

class UStaticMesh;
class UStaticMeshComponent;

/**
 * Asset settings the import scripts (tools/ue_import_*.py) need and the editor's Python can't reach from a commandlet:
 * there the static mesh editor subsystem doesn't exist, so EditorStaticMeshLibrary's build settings neither read nor
 * stick. Editor builds only; elsewhere the calls do nothing.
 */
UCLASS()
class SAM3D_API USimEditorScripting : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Shared by the aircraft builder and the editor preview. Returns the number of repainted slots. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Art")
	static int32 ApplyFlightPaint(UStaticMeshComponent* Component, const FString& ModelId);

	/** Close-up animation check on a transient component. Reports moving vertices and triangle totals. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Editor")
	static FString CheckFlightArt(UStaticMesh* Mesh);

	/** Sets a mesh's distance field resolution scale (LOD 0's build settings) and rebuilds it. False if it can't. */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Editor")
	static bool SetDistanceFieldScale(UStaticMesh* Mesh, float Scale);

	/** A mesh's distance field resolution scale (-1 if it has none to read). */
	UFUNCTION(BlueprintCallable, Category = "SAM3D|Editor")
	static float GetDistanceFieldScale(UStaticMesh* Mesh);
};
