#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ProceduralMeshComponent.h"
#include "MapGenerator.generated.h"

UENUM(BlueprintType)
enum class EMapQuadrant : uint8
{
    TopLeft     UMETA(DisplayName = "Nord-Ouest (NW)"),
    TopRight    UMETA(DisplayName = "Nord-Est (NE)"),
    BottomLeft  UMETA(DisplayName = "Sud-Ouest (SW)"),
    BottomRight UMETA(DisplayName = "Sud-Est (SE)")
};

UENUM(BlueprintType)
enum class EDesertBiome : uint8
{
    Desert,
    Oasis,
    Rocky
};

struct FDesertOasis
{
    float X = 0.0f;
    float Y = 0.0f;
    float Radius = 0.0f;
    float ShapeX = 0.0f;
    float ShapeY = 0.0f;
};

/** Zone protégée du relief (ville, camp...) : le terrain y garde sa hauteur de base. Coordonnées monde. */
USTRUCT(BlueprintType)
struct FMapFlatZone
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map")
    FVector Center = FVector::ZeroVector;

    /** Rayon totalement protégé. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map", meta = (ClampMin = "0.0"))
    float Radius = 5000.0f;

    /** Distance sur laquelle le relief revient progressivement. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Map", meta = (ClampMin = "1.0"))
    float Falloff = 5000.0f;
};

/** Version interne (coordonnées de la grille globale). */
struct FProtectedZone2D
{
    FVector2D Center = FVector2D::ZeroVector;
    float Radius = 0.0f;
    float Falloff = 1.0f;
};

UCLASS()
class KENSHILIKE_API AMapGenerator : public AActor
{
    GENERATED_BODY()

public:
    AMapGenerator();

    UFUNCTION(BlueprintCallable, CallInEditor, Category = "Map")
    void GenerateMap();

    UFUNCTION(BlueprintCallable, Category = "Map")
    float GetTerrainHeightAtWorld(float WorldX, float WorldY) const;

protected:
    virtual void OnConstruction(const FTransform& Transform) override;
    virtual void BeginPlay() override;

    UPROPERTY(VisibleAnywhere, Category = "Map")
    TObjectPtr<UProceduralMeshComponent> DesertMesh;

    UPROPERTY(VisibleAnywhere, Category = "Map")
    TObjectPtr<UProceduralMeshComponent> WaterMesh;

    UPROPERTY(EditAnywhere, Category = "Map|Generation")
    bool bAutoGenerate = true;

    UPROPERTY(EditAnywhere, Category = "Map|Quadrant")
    EMapQuadrant Quadrant = EMapQuadrant::TopLeft;

    UPROPERTY(EditAnywhere, Category = "Map|Generation", meta = (ClampMin = "2", ClampMax = "150"))
    int32 GridSize = 100;

    UPROPERTY(EditAnywhere, Category = "Map|Generation", meta = (ClampMin = "10.0"))
    float CellSize = 200.0f;

    UPROPERTY(EditAnywhere, Category = "Map|Generation")
    int32 MapSeed = 1337;

    // Terrain Désert
    UPROPERTY(EditAnywhere, Category = "Map|Terrain", meta = (ClampMin = "0.0"))
    float HeightScale = 300.0f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain", meta = (ClampMin = "0.00001"))
    float NoiseScale = 0.015f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain", meta = (ClampMin = "0.00001"))
    float DetailScale = 0.05f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain", meta = (ClampMin = "0.0"))
    float DetailStrength = 0.2f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain|Dunes", meta = (ClampMin = "0.0"))
    float DuneHeight = 90.0f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain|Dunes", meta = (ClampMin = "0.001"))
    float DuneFrequency = 0.05f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain|Dunes", meta = (ClampMin = "0.0", ClampMax = "360.0"))
    float DuneWindAngle = 35.0f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain|Dunes", meta = (ClampMin = "0.05", ClampMax = "1.0"))
    float DuneStretch = 0.35f;

    // Terrain Grand Canyon
    UPROPERTY(EditAnywhere, Category = "Map|Terrain|Canyon", meta = (ClampMin = "0.1"))
    float RockyHeightMultiplier = 1.8f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain|Canyon", meta = (ClampMin = "0.0"))
    float CanyonDepth = 1200.0f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain|Canyon", meta = (ClampMin = "0.0"))
    float TerraceStep = 140.0f;

    UPROPERTY(EditAnywhere, Category = "Map|Terrain", meta = (ClampMin = "10.0"))
    float TerrainUVWorldSize = 1000.0f;

    // Proportions : 3/4 Désert, 1/4 Canyon
    UPROPERTY(EditAnywhere, Category = "Map|Biomes", meta = (ClampMin = "0.5", ClampMax = "0.9"))
    float RockTransitionStart = 0.75f;

    UPROPERTY(EditAnywhere, Category = "Map|Biomes", meta = (ClampMin = "0.02", ClampMax = "0.2"))
    float RockTransitionWidth = 0.08f;

    // Oasis Profondes et Large (Largement augmentées)
    UPROPERTY(EditAnywhere, Category = "Map|Oasis", meta = (ClampMin = "1", ClampMax = "20"))
    int32 OasisCount = 5;

    UPROPERTY(EditAnywhere, Category = "Map|Oasis", meta = (ClampMin = "500.0"))
    float OasisRadius = 2500.0f; // Plus large

    UPROPERTY(EditAnywhere, Category = "Map|Oasis", meta = (ClampMin = "10.0", ClampMax = "500.0"))
    float OasisDepth = 200.0f; // Beaucoup plus profond

    UPROPERTY(EditAnywhere, Category = "Map|Oasis", meta = (ClampMin = "0.5", ClampMax = "3.0"))
    float WaterRadiusRatio = 2.2f; // L'eau s'étale sur une très large portion de l'oasis

    // --- Relief : mesas et grandes dunes (ajoutés par-dessus le terrain de base) ---
    // Le relief est coupé dans les villes et autour des oasis : ce qui y est posé ne bouge pas.

    UPROPERTY(EditAnywhere, Category = "Map|Relief")
    bool bEnableRelief = true;

    /** Hauteur des plateaux rocheux (mesas). */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Mesas", meta = (ClampMin = "0.0"))
    float MesaHeight = 2200.0f;

    /** Fréquence des mesas, en cycles par cellule (plus petit = mesas plus grandes et plus rares). */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Mesas", meta = (ClampMin = "0.0001"))
    float MesaFrequency = 0.016f;

    /** Seuil du bruit au-dessus duquel une mesa apparaît (plus haut = moins de mesas). */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Mesas", meta = (ClampMin = "-1.0", ClampMax = "1.0"))
    float MesaThreshold = 0.28f;

    /** Largeur de la pente des falaises dans l'espace du bruit (plus petit = falaises plus abruptes). */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Mesas", meta = (ClampMin = "0.005", ClampMax = "0.5"))
    float MesaCliffWidth = 0.07f;

    /** Hauteur d'une strate des falaises (0 = pas de strates). */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Mesas", meta = (ClampMin = "0.0"))
    float MesaTerraceStep = 450.0f;

    /** Grandes dunes ondulées entre les mesas. */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Dunes", meta = (ClampMin = "0.0"))
    float BigDuneHeight = 420.0f;

    UPROPERTY(EditAnywhere, Category = "Map|Relief|Dunes", meta = (ClampMin = "0.0001"))
    float BigDuneFrequency = 0.022f;
    /** Collines douces à grande échelle. */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Dunes", meta = (ClampMin = "0.0"))
    float HillHeight = 700.0f;

    /** Protège automatiquement chaque TownZone du niveau. */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Protection")
    bool bProtectTownZones = true;

    /** Marge ajoutée autour de la boîte d'une ville (en unités). */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Protection", meta = (ClampMin = "0.0"))
    float TownProtectMargin = 2500.0f;

    UPROPERTY(EditAnywhere, Category = "Map|Relief|Protection", meta = (ClampMin = "1.0"))
    float TownProtectFalloff = 7000.0f;

    /** Autres zones à garder à plat (camps, points d'intérêt...). */
    UPROPERTY(EditAnywhere, Category = "Map|Relief|Protection")
    TArray<FMapFlatZone> ExtraFlatZones;

    /** Dernières villes trouvées (gardées si les TownZone ne sont pas encore chargées à la construction). */
    UPROPERTY(VisibleAnywhere, AdvancedDisplay, Category = "Map|Relief|Protection")
    TArray<FMapFlatZone> CachedTownZones;

    // Matériaux
    UPROPERTY(EditAnywhere, Category = "Map|Appearance")
    TObjectPtr<UMaterialInterface> DesertMaterial;

    UPROPERTY(EditAnywhere, Category = "Map|Appearance")
    TObjectPtr<UMaterialInterface> WaterMaterial;

private:
    void ClearGenerated();
    void ApplyMaterials();
    void BuildTerrainMesh();
    void BuildWater();

    TArray<FDesertOasis> GenerateGlobalOases(float GlobalMapExtent) const;
    float OasisNormalizedDistance(float X, float Y, const TArray<FDesertOasis>& OasesList) const;

    void ComputeBiomeWeights(float X, float Y, float GlobalMapExtent, float* OutW) const;
    float ComputeHeight(float X, float Y, float GlobalMapExtent, const float* W, float OasisDist) const;

    float SampleHeightAtWorld(float WorldX, float WorldY, float GlobalMapExtent) const;

    /** Relief ajouté (mesas + dunes + collines), avant masquage. */
    float ComputeRelief(float Cx, float Cy) const;
    /** 1 = relief complet, 0 = zone protégée. */
    float ReliefMask(float X, float Y) const;
    void GatherProtectedZones();
    FVector2D QuadrantOffset() const;

    TArray<FProtectedZone2D> ProtectedZones;
    FVector SampleNormalAtWorld(float WorldX, float WorldY, float GlobalMapExtent) const;

    TArray<FLinearColor> TerrainTint;
    TArray<uint8> BlockedGrid;
    TArray<EDesertBiome> BiomeGrid;
    TArray<float> HeightGrid;

    int32 GridVerts = 0;
};