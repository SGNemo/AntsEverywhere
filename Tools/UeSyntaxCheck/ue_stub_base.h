#pragma once
// Grober Ersatz für Unreal-Header: nur für clang -fsyntax-only gegen SimCore.
#include <cstdint>
#include <cstddef>
#include <vector>
#include <unordered_map>
#include <map>
#include <utility>
#include <functional>
#include <memory>
#include <initializer_list>
#define override
typedef int32_t int32; typedef uint32_t uint32; typedef int64_t int64; typedef uint64_t uint64;
typedef uint8_t uint8; typedef int8_t int8; typedef uint16_t uint16; typedef int16_t int16;
typedef wchar_t TCHAR; typedef char ANSICHAR; typedef char UTF8CHAR;
#define TEXT(x) L##x
#define ANTSEVERYWHERE_API
#define ANTSIMCORE_API
#define UCLASS(...)
#define USTRUCT(...)
#define UENUM(...)
#define UPROPERTY(...)
#define UFUNCTION(...)
#define UMETA(...)
#define GENERATED_BODY() public: using Super = ::UEAny; using ThisClass = ::UEAny;
#define GENERATED_USTRUCT_BODY() GENERATED_BODY()
#define FORCEINLINE inline
#define check(x) ((void)(x))
#define checkf(x, ...) ((void)(x))
#define ensure(x) (x)
#define verify(x) (x)
#define UE_ARRAY_COUNT(a) (sizeof(a)/sizeof((a)[0]))
#define INDEX_NONE (-1)
#define MIN_int32 ((int32)0x80000000)
template<int N> struct TInlineAllocator {};
#define UE_SOURCE_LOCATION L""
#define DECLARE_LOG_CATEGORY_EXTERN(n, ...) extern UEAny n;
#define DEFINE_LOG_CATEGORY(n) UEAny n;
#define DEFINE_LOG_CATEGORY_STATIC(n, ...) static UEAny n;
#define UE_LOG(cat, verb, fmt, ...) do { (void)(cat); UELogCheck(fmt, ##__VA_ARGS__); } while (0)
#define TRACE_CPUPROFILER_EVENT_SCOPE(n)
#define CSV_DEFINE_CATEGORY(...)
#define CSV_CUSTOM_STAT(...)
#define CSV_EVENT_GLOBAL(...)
#define CSV_SCOPED_TIMING_STAT(...)
#define RETURN_QUICK_DECLARE_CYCLE_STAT(...) return UEAny();
#define IMPLEMENT_PRIMARY_GAME_MODULE(...)
#define IMPLEMENT_MODULE(...)
#define TCHAR_TO_ANSI(x) ((const char*)(x))
#define NAME_None 0
#define TCHAR_TO_UTF8(x) ((const char*)(x))
#define UTF8_TO_TCHAR(x) ((const TCHAR*)(x))
#define ANSI_TO_TCHAR(x) ((const TCHAR*)(x))
#define SNew(T) (UEAny())
#define SAssignNew(v, T) (UEAny())
#define SLATE_BEGIN_ARGS(T) public: struct FArguments : UEAny { FArguments() {}
#define SLATE_ARGUMENT(T, N) FArguments& N(T) { return *this; } T _##N;
#define SLATE_ATTRIBUTE(T, N) FArguments& N(T) { return *this; }
#define SLATE_END_ARGS() };
struct UEAny;
template<class... A> void UELogCheck(const TCHAR*, A&&...) {}
struct UEAny
{
	UEAny() {}
	template<class A0> explicit UEAny(A0&&) {}
	template<class A0, class A1, class... A> UEAny(A0&&, A1&&, A&&...) {}
	virtual ~UEAny() {}
	template<class T> operator T&() const { static char buf[sizeof(T) > 0 ? sizeof(T) : 1]; return *(T*)buf; }
	UEAny* operator->() const { return const_cast<UEAny*>(this); }
	UEAny& operator*() const { return *const_cast<UEAny*>(this); }
	template<class T> UEAny operator[](T&&) const { return {}; }
	template<class... A> UEAny operator()(A&&...) const { return {}; }
	template<class T> UEAny& operator=(T&&) { return *this; }
	UEAny(const UEAny&) {}
	UEAny& operator=(const UEAny&) { return *this; }
	bool operator!() const { return false; }
	explicit operator bool() const { return true; }
	UEAny* begin() const { return nullptr; }
	UEAny* end() const { return nullptr; }
	template<class T0 = void, class... A> static UEAny Contains(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Initialize(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Deinitialize(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetWorldSettings(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetAbs(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetBounds(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Max3(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Normalize(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UnrotateVector(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FindBetweenNormals(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetVisibleInRayTracing(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetEvaluateWorldPositionOffset(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetWorldPositionOffsetDisableDistance(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetCustomDataValue(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MarkRenderStateDirty(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetScale3D(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AddToTranslation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UpdateInstanceTransform(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetRelativeTransform(A&&...) { return UEAny(); }
	bool bAffectDistanceFieldLighting = false;
	template<class T0 = void, class... A> static UEAny Pow(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetStaticMeshComponent(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RotateVector(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreateAndSetMaterialInstanceDynamic(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny K2_GetScalarParameterValue(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DeprojectMousePositionToWorld(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetActorTransform(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetComponentTransform(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetInputMouseDelta(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetOwner(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetWorld(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsInputKeyDown(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetActorLocationAndRotation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetActorLocation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetActorRotation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetInputMode(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny WasInputKeyJustPressed(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreateDefaultSubobject(A&&...) { return UEAny(); }
	static UEAny bShowMouseCursor;
	static UEAny bEnableClickEvents;
	static UEAny PlayerControllerClass;
	static UEAny DefaultPawnClass;
	static UEAny ChildSlot;
	static UEAny VAlign_Top;
	template<class T0 = void, class... A> static UEAny ButtonColorAndOpacity(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetBox(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Param(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FillWidth(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsFocusable(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ColorAndOpacity(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ColorAndOpacity_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ShadowOffset(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ShadowColorAndOpacity_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Justification(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MaxDesiredWidth(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Visibility(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BorderBackgroundColor_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ContentPadding(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetGameCameraCutThisFrame(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetWorldLocation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetWorldRotation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetWorldLocationAndRotation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetComponentLocation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetRightVector(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetLightSourceAngle(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RecaptureSky(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetTranslucentSortPriority(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetViewTarget(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreateDynamicMaterialInstance(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Tan(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FInterpConstantTo(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FInterpTo(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FRand(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetEmpty(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MakeFromYZ(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetIntensityUnits(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny HeightOverride(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FillHeight(A&&...) { return UEAny(); }
	static UEAny VAlign_Bottom;
	static UEAny bAffectDynamicIndirectLighting;
	static UEAny SourceType;
	static UEAny SkyDistanceThreshold;
	static UEAny bLowerHemisphereIsBlack;
	static UEAny bOverride_AutoExposureBias;
	static UEAny AutoExposureBias;
	static UEAny Bounds;
	static UEAny VAlign_Center;
	static UEAny VAlign_Fill;
	static UEAny HAlign_Left;
	static UEAny HAlign_Right;
	static UEAny HAlign_Center;
	static UEAny HAlign_Fill;
	static UEAny PrimaryActorTick;
	static UEAny PrimaryComponentTick;
	static UEAny RootComponent;

	template<class T0 = void, class... A> static UEAny Abs(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ActiveAnts(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ActorHasTag(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Add(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AddDefaulted(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AddInstances(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AddLambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AddPart(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AddSlot(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AddViewportWidgetContent(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AfterTicks(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Allocate(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AphidCount(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ApplyMaterials(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ApplyPhase(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ApplySetting(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ApplySimSetting(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ApplyXRayLighting(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Arm(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Atof(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Atoi(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AutoHeight(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AutoWidth(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AutoWrapText(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny AverageMoisture(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BatchUpdateInstancesTransforms(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetHasPerInstancePrevTransforms(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Begin(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BeginDestroy(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BeginPlay(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BlockCenter(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BlockSize(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BorderBackgroundColor(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BorderImage(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildChunks(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildColonyText(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildFrame(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildFromMeshDescriptions(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildPart(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildParts(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildStaticParts(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildStatusText(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny BuildText(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ButtonColorAndOpacity_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CacheTexts(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Cam(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CellToUe(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Center(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ChunkMesh(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Clamp(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Clear(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ClearAllMeshSections(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ClearInstances(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ClearMeshSection(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ClearSimSettingOverrides(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CollectDirty(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ColonyText(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Colored(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Coord(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Cos(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Create(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreateLambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreateMeshSection_LinearColor(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreatePolygonGroup(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreateTriangle(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreateVertex(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CreateVertexInstance(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CurrentMeshMode(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DayOfYear(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DayPhase(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DegreesToRadians(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DestroyComponent(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DirtyCount(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Dispose(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Dist(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Distance(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny CrossProduct(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny StartsWith(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SizeSquared(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DotProduct(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DrawAnts(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DrawPheromones(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny DryOut(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Empty(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny EndPlay(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Ensure(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny EnsureBuilt(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Equals(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Exec(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Execute(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Exp(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FastForward(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Find(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FindDeltaAngleDegrees(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Finish(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FloorToInt(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Fmod(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Font(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FreeSim(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FromSeconds(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny FromString(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Get(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetActorForwardVector(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetActorLocation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetActorRotation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetBrush(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetCPUBrand(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetCameraCacheView(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetCameraLocation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetComponent(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetCreatures(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetData(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetDefaultFontStyle(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetDeltaSeconds(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetFirstPlayerController(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetHabitat(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetInstanceCount(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetLightColor(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetLightComponent(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetMappedRangeValueClamped(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetMaterial(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetPawn(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetPolygonGroupMaterialSlotNames(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetSafeNormal(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetSetting(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetSimSetting(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetStatId(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetStaticMaterials(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetSubsystem(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetUnitAxis(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetValueOnGameThread(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetVertexInstanceBinormalSigns(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetVertexInstanceColors(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetVertexInstanceNormals(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetVertexInstanceTangents(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetVertexInstanceUVs(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetVertexPositions(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny GetWorldContexts(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny HAlign(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny HabitatText(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Handled(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny HideAll(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny HorizontalSide(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny InBounds(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Index(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Init(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny InitSimulation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny InverseTransformPosition(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny InverseTransformVectorNoScale(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny TransformVectorNoScale(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsChecked_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsCompleted(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsCreated(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsCut(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsEmpty(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsGameWorld(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsNearlyEqual(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsNearlyZero(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsNumeric(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsValid(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsVisible(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny IsWinter(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Keeper(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny KeeperDefault(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny KeeperHelp(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny LampOn(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Launch(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny LaunchSim(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Length(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Lerp(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ListSettingsText(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ListSimSettings(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny LoadDefaultMaterials(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny LoadMat(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny LoadMaterials(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Loge(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MakeDish(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MakeFromX(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MakeFromZ(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MakeFromXY(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MakeFromXZ(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MakeISM(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MarkAllDirty(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MaterialGroup(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Max(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MaxDensity(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MaxIndices(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny MaxVertices(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Memcpy(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Min(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny NestProgress(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Now(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Num(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny NumberOfCoresIncludingHyperthreads(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny OnCheckStateChanged_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny OnClicked_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny OnRegister(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny OnValueChanged_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Owner(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Padding(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Pan(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny PartName(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny PlaceDish(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny PlaceParts(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny PlayerTick(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny PoseFrame(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Printf(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ProjectSavedDir(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny QueenAlive(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RadiansToDegrees(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RandRange(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RaycastSoil(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RefreshParams(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Register(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RegisterComponent(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Remove(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RemoveViewportWidgetContent(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Reserve(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ReserveNewEdges(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ReserveNewTriangles(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ReserveNewVertexInstances(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ReserveNewVertices(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Reset(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ResetCamera(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ResetLayout(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ResetView(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Restart(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RoomTemperature(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Rotate(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Rotator(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RoundToFloat(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny RoundToInt(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SanitizeFloat(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SaveStringToFile(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Schedule(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ScheduleBodies(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ScheduleTicks(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Season(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Seconds(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SeedUsed(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SelectDetail(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Set(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetActorHiddenInGame(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetCanEverAffectNavigation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetCastShadow(A&&...) { return UEAny(); }
	void SetRenderCustomDepth(bool) {}
	template<class T0 = void, class... A> static UEAny SetCastShadows(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetCustomPrimitiveDataFloat(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetCollisionEnabled(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetCustomData(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetFieldOfView(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetFocus(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetHideCursorDuringCapture(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetInstances(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetIntensity(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetLightColor(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetLockMouseToViewportBehavior(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetMaterial(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetMobility(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetNum(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetNumChannels(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetNumUninitialized(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetNumZeroed(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetRelativeLocation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetRelativeRotation(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetRelativeScale3D(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetScalarParameterValue(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetShadows(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetSpeed(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetStaticMesh(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetVectorParameterValue(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetVisibility(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SetupAttachment(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Side(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SideName(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SimSettingOverrides(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SimulatedSeconds(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Sin(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Slot(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SnapToSide(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SnapToTop(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SnapshotChunks(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SoilTopWorldZ(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Sort(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SpawnActor(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SpeedValue(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Sqrt(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny StartPlay(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny StartWinter(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny StaticClass(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny StatusText(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SurfaceAtCell(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SurfacePoint(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny SyncChunkVisibility(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny TRS(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny TemperatureAt(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Terrarium(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Text(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Text_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Tick(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Times(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ToLower(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ToMilliseconds(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ToQuat(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ToSharedRef(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ToSim(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ToString(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ToUE(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ToUEf(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Total(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny TransformPosition(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Triangles(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny TrimStartAndEnd(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UpdateCreatures(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UpdateDepthOfField(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UpdateFill(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UpdateHabitat(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UpdateLights(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UpdatePart(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UpdatePrey(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny UploadChunkMeshes(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny VAlign(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Value_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Vector(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Vertices(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny ViewSide(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Visibility_Lambda(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Wait(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny WaitForSim(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny WaterAt(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny WaterAtRay(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny WaterCenter(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny WidthOverride(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny World(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny WorldToCell(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny Zoom(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny c_str(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny clamp(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny csv(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny get(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny keeper(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny md(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny mg(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny set(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny size(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny speed(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny vector(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny view(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny x(A&&...) { return UEAny(); }
	template<class T0 = void, class... A> static UEAny y(A&&...) { return UEAny(); }
	static UEAny Air;
	static UEAny AntCount;
	static UEAny AntCountSetting;
	static UEAny Ants;
	static UEAny Aphids;
	static UEAny AphidsEaten;
	static UEAny Asleep;
	static UEAny BasicShapeMaterial;
	static UEAny BodyMs;
	static UEAny Bottom;
	static UEAny Callows;
	static UEAny CameraDistance;
	static UEAny Capacity;
	static UEAny Carrying;
	static UEAny CastShadow;
	static UEAny Cells;
	static UEAny Chambers;
	static UEAny Checked;
	static UEAny Chunk;
	static UEAny ChunkDirty;
	static UEAny ChunkSize;
	static UEAny CleanWaste;
	static UEAny Clock;
	static UEAny Collapsed;
	static UEAny Collapses;
	static UEAny CollideFocus;
	static UEAny CollideRadius;
	static UEAny Count;
	static UEAny Counts;
	static UEAny CreaturesMs;
	static UEAny Cricket;
	static UEAny Cube;
	static UEAny Custom;
	static UEAny CutDepth;
	static UEAny CutSide;
	static UEAny Cylinder;
	static UEAny DayClock;
	static UEAny Density;
	static UEAny Depth;
	static UEAny DepthOfFieldFocalDistance;
	static UEAny DepthOfFieldFstop;
	static UEAny DepthOfFieldSensorWidth;
	static UEAny DetailDistance;
	static UEAny DigPher;
	static UEAny Digging;
	static UEAny DirtyChunksLeft;
	static UEAny DirtyLeft;
	static UEAny Disturb;
	static UEAny DoNotLock;
	static UEAny Down;
	static UEAny Drinks;
	static UEAny Dropped;
	static UEAny Dug;
	static UEAny Eggs;
	static UEAny EggsEaten;
	static UEAny EggsLaid;
	static UEAny Endless;
	static UEAny Far;
	static UEAny Fill;
	static UEAny Five;
	static UEAny FlownGynes;
	static UEAny FlownMales;
	static UEAny Food;
	static UEAny FoodTrail;
	static UEAny Foragers;
	static UEAny ForceUTF8WithoutBOM;
	static UEAny ForwardVector;
	static UEAny Four;
	static UEAny Fps;
	static UEAny FrameMs;
	static UEAny GPUCsvStatsEnabled;
	static UEAny Game;
	static UEAny GameMs;
	static UEAny GameViewport;
	static UEAny GpuMs;
	static UEAny GrainMaterial;
	static UEAny Grid;
	static UEAny H;
	static UEAny Heat;
	static UEAny HeightMap;
	static UEAny Hibernating;
	static UEAny Honey;
	static UEAny Hungry;
	static UEAny Hyphen;
	static UEAny Identity;
	static UEAny IgnoreCase;
	static UEAny Indices;
	static UEAny InitialHeight;
	static UEAny InitializationValues;
	static UEAny InnerR;
	static UEAny Insect;
	static UEAny Inst;
	static UEAny Instances;
	static UEAny Intensity;
	static UEAny Items;
	static UEAny Jobs;
	static UEAny Key;
	static UEAny KnowFood;
	static UEAny Lamp;
	static UEAny LampPower;
	static UEAny Larvae;
	static UEAny LastAction;
	static UEAny LastFar;
	static UEAny LastInstances;
	static UEAny LastMid;
	static UEAny LastNear;
	static UEAny Left;
	static UEAny LeftMouseButton;
	static UEAny LeftShift;
	static UEAny Light;
	static UEAny LightMode;
	static UEAny Liquid;
	static UEAny LiquidTop;
	static UEAny MaterialFolder;
	static UEAny MaxPrey;
	static UEAny Mealworm;
	static UEAny MeshBuildMs;
	static UEAny MeshMs;
	static UEAny MeshResults;
	static UEAny Mid;
	static UEAny Moisture;
	static UEAny Motion;
	static UEAny MouseScrollDown;
	static UEAny MouseScrollUp;
	static UEAny Movable;
	static UEAny Ms;
	static UEAny N;
	static UEAny Name;
	static UEAny Near;
	static UEAny NestNumber;
	static UEAny NestWorkers;
	static UEAny No;
	static UEAny NoCollision;
	static UEAny None;
	static UEAny Normals;
	static UEAny NumCustomDataFloats;
	static UEAny NumPadFive;
	static UEAny NumPadFour;
	static UEAny NumPadOne;
	static UEAny NumPadThree;
	static UEAny NumPadTwo;
	static UEAny NumSpeeds;
	static UEAny Nurses;
	static UEAny Object;
	static UEAny Off;
	static UEAny On;
	static UEAny OnPostWorldInitialization;
	static UEAny One;
	static UEAny OuterR;
	static UEAny Outside;
	static UEAny PIE;
	static UEAny Part;
	static UEAny Perf;
	static UEAny Phase;
	static UEAny PherMs;
	static UEAny PheromoneMs;
	static UEAny Pitch;
	static UEAny Plant;
	static UEAny PlayerCameraManager;
	static UEAny PostProcessBlendWeight;
	static UEAny PostProcessSettings;
	static UEAny PreyCuts;
	static UEAny PreyItems;
	static UEAny Profile;
	static UEAny Protein;
	static UEAny Pupae;
	static UEAny R;
	static UEAny Red;
	static UEAny RemeshChunks;
	static UEAny RemeshMs;
	static UEAny RenderMs;
	static UEAny Resting;
	static UEAny ResultsMode;
	static UEAny RhiMs;
	static UEAny Rig;
	static UEAny Right;
	static UEAny RightMouseButton;
	static UEAny RightShift;
	static UEAny Rim;
	static UEAny RimUp;
	static UEAny Room;
	static UEAny Satiety;
	static UEAny SeasonDrop;
	static UEAny Seed;
	static UEAny Settings;
	static UEAny SimTaskMs;
	static UEAny SimTicks;
	static UEAny SimWaitMs;
	static UEAny Soil;
	static UEAny SoilTop;
	static UEAny Sources;
	static UEAny SpaceBar;
	static UEAny Speed;
	static UEAny SpeedIndex;
	static UEAny Sphere;
	static UEAny Stats;
	static UEAny Submeshes;
	static UEAny Subtract;
	static UEAny Sugar;
	static UEAny SugarWater;
	static UEAny Tab;
	static UEAny Taps;
	static UEAny Target;
	static UEAny TaskCount;
	static UEAny Tasks;
	static UEAny TempOffset;
	static UEAny Three;
	static UEAny TickSeconds;
	static UEAny TimeScale;
	static UEAny TrailPher;
	static UEAny Trapped;
	static UEAny Tri;
	static UEAny Two;
	static UEAny Type;
	static UEAny UV;
	static UEAny Ue;
	static UEAny Unchecked;
	static UEAny Up;
	static UEAny UpVector;
	static UEAny RightVector;
	static UEAny Used;
	static UEAny Uvs;
	static UEAny Value;
	static UEAny VertexMap;
	static UEAny Visible;
	static UEAny Vorne;
	static UEAny Water;
	static UEAny Wetness;
	static UEAny Wings;
	static UEAny Winter;
	static UEAny WinterLeft;
	static UEAny X;
	static UEAny Y;
	static UEAny Yaw;
	static UEAny Year;
	static UEAny Z;
	static UEAny ZeroVector;
	static UEAny Zufaellig;
	static UEAny _Owner;
	static UEAny amount;
	static UEAny antCount;
	static UEAny antsFar;
	static UEAny antsMid;
	static UEAny antsNear;
	static UEAny bBuildSimpleCollision;
	static UEAny bCanEverTick;
	static UEAny bCollapsed;
	static UEAny bColonyGrows;
	static UEAny bCommitMeshDescription;
	static UEAny bDayNight;
	static UEAny bDepthOfField;
	static UEAny bFastBuild;
	static UEAny bInitialized;
	static UEAny bMarkPackageDirty;
	static UEAny bOverride_DepthOfFieldFocalDistance;
	static UEAny bOverride_DepthOfFieldFstop;
	static UEAny bOverride_DepthOfFieldSensorWidth;
	static UEAny bPaused;
	static UEAny bRealTimeCapture;
	static UEAny bRealisticSand;
	static UEAny bShadows;
	static UEAny bShowHelp;
	static UEAny bShowPheromones;
	static UEAny bUseAsyncCooking;
	static UEAny bXRay;
	static UEAny bench;
	static UEAny callowAge;
	static UEAny capacity;
	static UEAny carrying;
	static UEAny cell;
	static UEAny cellSize;
	static UEAny cells;
	static UEAny chunk;
	static UEAny chunks;
	static UEAny col;
	static UEAny colonyGrows;
	static UEAny counts;
	static UEAny cs;
	static UEAny cut;
	static UEAny data;
	static UEAny day;
	static UEAny daynight;
	static UEAny density;
	static UEAny depth;
	static UEAny detailDistance;
	static UEAny eggSeconds;
	static UEAny endless;
	static UEAny exe;
	static UEAny f;
	static UEAny farDistance;
	static UEAny fill;
	static UEAny first;
	static UEAny full;
	static UEAny fwd;
	static UEAny generated;
	static UEAny grid;
	static UEAny h;
	static UEAny habitat;
	static UEAny half;
	static UEAny idx;
	static UEAny indices;
	static UEAny initialHeight;
	static UEAny inner;
	static UEAny kind;
	static UEAny larvaSeconds;
	static UEAny list;
	static UEAny math;
	static UEAny moisture;
	static UEAny nestStart;
	static UEAny normals;
	static UEAny nrm;
	static UEAny origin;
	static UEAny overrides;
	static UEAny pause;
	static UEAny perf;
	static UEAny pher;
	static UEAny pos;
	static UEAny pupaSeconds;
	static UEAny py;
	static UEAny queenParts;
	static UEAny reset;
	static UEAny restart;
	static UEAny scale;
	static UEAny second;
	static UEAny side;
	static UEAny simasync;
	static UEAny sizeX;
	static UEAny sizeY;
	static UEAny sizeZ;
	static UEAny slideRate;
	static UEAny sourceVolume;
	static UEAny sourceX;
	static UEAny sourceZ;
	static UEAny status;
	static UEAny string;
	static UEAny tan;
	static UEAny textureTile;
	static UEAny timeLapse;
	static UEAny topY;
	static UEAny up;
	static UEAny uproject;
	static UEAny uv;
	static UEAny uvs;
	static UEAny vertexMap;
	static UEAny vertices;
	static UEAny w;
	static UEAny wetness;
	static UEAny xray;
	static UEAny yearOn;
	static UEAny z;
};
template<class T> UEAny operator+(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator+(T&&, const UEAny&);
template<class T> UEAny operator-(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator-(T&&, const UEAny&);
template<class T> UEAny operator*(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator*(T&&, const UEAny&);
template<class T> UEAny operator/(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator/(T&&, const UEAny&);
template<class T> UEAny operator|(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator|(T&&, const UEAny&);
template<class T> UEAny operator&(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator&(T&&, const UEAny&);
template<class T> UEAny operator^(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator^(T&&, const UEAny&);
template<class T> UEAny operator<(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator<(T&&, const UEAny&);
template<class T> UEAny operator>(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator>(T&&, const UEAny&);
template<class T> UEAny operator<=(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator<=(T&&, const UEAny&);
template<class T> UEAny operator>=(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator>=(T&&, const UEAny&);
template<class T> UEAny operator==(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator==(T&&, const UEAny&);
template<class T> UEAny operator!=(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator!=(T&&, const UEAny&);
template<class T> UEAny operator%(const UEAny&, T&&);
template<class T, class = std::enable_if_t<!std::is_base_of_v<UEAny, std::decay_t<T>>>> UEAny operator%(T&&, const UEAny&);
template<class T> UEAny& operator+=(UEAny&, T&&);
template<class T> UEAny& operator-=(UEAny&, T&&);
template<class T> UEAny& operator*=(UEAny&, T&&);
template<class T> UEAny& operator/=(UEAny&, T&&);
template<class T> UEAny& operator|=(UEAny&, T&&);
template<class T> UEAny& operator&=(UEAny&, T&&);
inline UEAny operator-(const UEAny&);

// Container mit echter Typprüfung der Elemente
template<class T, class Alloc = void> struct TArray
{
	std::vector<T> v;
	TArray() {}
	TArray(std::initializer_list<T> l) : v(l) {}
	int32 Num() const { return (int32)v.size(); }
	T& operator[](int32 i) { return v[i]; }
	const T& operator[](int32 i) const { return v[i]; }
	T* GetData() { return v.data(); }
	const T* GetData() const { return v.data(); }
	int32 Add(const T& x) { v.push_back(x); return Num() - 1; }
	int32 Add(T&& x) { v.push_back(std::move(x)); return Num() - 1; }
	template<class... A> int32 Emplace(A&&... a) { v.emplace_back(std::forward<A>(a)...); return Num() - 1; }
	template<class... A> T& Emplace_GetRef(A&&... a) { v.emplace_back(std::forward<A>(a)...); return v.back(); }
	T& AddDefaulted_GetRef() { v.emplace_back(); return v.back(); }
	int32 AddDefaulted(int32 n = 1) { v.resize(v.size() + n); return 0; }
	int32 AddUninitialized(int32 n = 1) { v.resize(v.size() + n); return 0; }
	int32 AddZeroed(int32 n = 1) { v.resize(v.size() + n); return 0; }
	int32 AddUnique(const T& x) { return Add(x); }
	void Append(const TArray& o) { }
	void Append(const T*, int32) { }
	template<class... A> void SetNum(int32 n, A...) { v.resize(n); }
	template<class... A> void SetNumUninitialized(int32 n, A...) { v.resize(n); }
	template<class... A> void SetNumZeroed(int32 n, A...) { v.resize(n); }
	void Init(const T& x, int32 n) { v.assign(n, x); }
	template<class... A> void Reset(A...) { v.clear(); }
	template<class... A> void Empty(A...) { v.clear(); }
	void Reserve(int32) {}
	void Shrink() {}
	template<class... A> void RemoveAt(int32, A...) {}
	template<class... A> void RemoveAtSwap(int32, A...) {}
	int32 Remove(const T&) { return 0; }
	template<class P> int32 RemoveAll(P) { return 0; }
	bool Contains(const T&) const { return false; }
	int32 Find(const T&) const { return -1; }
	bool IsValidIndex(int32 i) const { return i >= 0 && i < Num(); }
	bool IsEmpty() const { return v.empty(); }
	T& Last(int32 i = 0) { return v.back(); }
	const T& Last(int32 i = 0) const { return v.back(); }
	T Pop(...) { return v.back(); }
	void Push(const T& x) { v.push_back(x); }
	template<class P> void Sort(P) {}
	void Sort() {}
	void Swap(int32, int32) {}
	size_t GetAllocatedSize() const { return 0; }
	auto begin() { return v.begin(); } auto end() { return v.end(); }
	auto begin() const { return v.begin(); } auto end() const { return v.end(); }
};
template<class K, class V> struct TPair { K Key; V Value; };
template<class K, class V> struct TMap
{
	std::vector<TPair<K, V>> v;
	V* Find(const K&) { return nullptr; }
	const V* Find(const K&) const { return nullptr; }
	V& FindOrAdd(const K&) { return v[0].Value; }
	V& Add(const K&, const V&) { return v[0].Value; }
	V& Add(const K&) { return v[0].Value; }
	V FindRef(const K&) const { return V(); }
	bool Contains(const K&) const { return false; }
	int32 Remove(const K&) { return 0; }
	int32 Num() const { return 0; }
	template<class... A> void Empty(A...) {}
	template<class... A> void Reset(A...) {}
	V& operator[](const K&) { return v[0].Value; }
	auto begin() { return v.begin(); } auto end() { return v.end(); }
	auto begin() const { return v.begin(); } auto end() const { return v.end(); }
};
template<class T> struct TObjectPtr
{
	T* p = nullptr;
	TObjectPtr() {}
	TObjectPtr(T* x) : p(x) {}
	TObjectPtr(std::nullptr_t) {}
	template<class U> TObjectPtr(U* x) : p(x) {}
	T* operator->() const { return p; }
	T& operator*() const { return *p; }
	operator T*() const { return p; }
	T* Get() const { return p; }
	explicit operator bool() const { return p != nullptr; }
};
template<class T> struct TWeakObjectPtr
{
	T* p = nullptr;
	TWeakObjectPtr() {}
	void Reset() {}
	TWeakObjectPtr(T* x) : p(x) {}
	template<class U> TWeakObjectPtr(U* x) : p(x) {}
	template<class U> TWeakObjectPtr(const TObjectPtr<U>& x) : p(x.p) {}
	T* Get() const { return p; }
	T* operator->() const { return p; }
	bool IsValid() const { return p != nullptr; }
	bool operator==(const TWeakObjectPtr&) const { return true; }
	explicit operator bool() const { return p != nullptr; }
};
template<class T> struct std::hash<TWeakObjectPtr<T>> { size_t operator()(const TWeakObjectPtr<T>&) const { return 0; } };
template<class T> struct TUniquePtr : std::unique_ptr<T> { using std::unique_ptr<T>::unique_ptr; };
template<class T> struct TSharedPtr : UEAny { using UEAny::UEAny; T* operator->() const { return nullptr; } T* Get() const { return nullptr; } bool IsValid() const { return true; } };
template<class T> struct TSharedRef : UEAny { using UEAny::UEAny; T* operator->() const { return nullptr; } };
template<class T, class... A> TSharedRef<T> MakeShared(A&&...);
template<class T, class... A> TSharedRef<T> MakeShareable(T*);
template<class F> struct TFunction : std::function<F> { using std::function<F>::function; };
template<class F> struct TFunctionRef : std::function<F> { using std::function<F>::function; };
template<class T> struct TAttribute : UEAny { using UEAny::UEAny; };
template<class T> struct TActorIterator { TActorIterator(...) {} explicit operator bool() const { return false; } void operator++() {} T* operator*() const { return nullptr; } T* operator->() const { return nullptr; } };
template<class T> struct TAutoConsoleVariable : UEAny { using UEAny::UEAny; T GetValueOnGameThread() const { return T(); } T GetValueOnAnyThread() const { return T(); } };
template<class T, class... A> T* NewObject(A&&...);
template<class T, class... A> T* Cast(A&&...);
template<class T, class... A> T* CastChecked(A&&...);
template<class T, class... A> T* LoadObject(A&&...);
template<class T, class... A> T* FindObject(A&&...);
template<class T> bool IsValid(const T&) { return true; }
inline bool IsValid(const void*) { return true; }
template<class T> T* GetMutableDefault();
template<class T> const T* GetDefault();
template<class T> struct TVertexAttributesRef : UEAny { using UEAny::UEAny; };
template<class T> struct TVertexInstanceAttributesRef : UEAny { using UEAny::UEAny; };
template<class T> struct TSubclassOf : UEAny { using UEAny::UEAny; };
struct ConstructorHelpers { template<class T> struct FObjectFinder { FObjectFinder(const TCHAR*) {} T* Object = nullptr; bool Succeeded() const { return true; } }; };
namespace UE { namespace Tasks { enum class ETaskPriority { High, Normal, BackgroundHigh, BackgroundNormal, BackgroundLow }; struct FTask : UEAny { using UEAny::UEAny; }; template<class F, class... A> FTask Launch(A&&...); template<class... A> FTask Launch(A&&...); } }
template<class... A> void ParallelFor(A&&...);
template<class T> constexpr T* GetTypedOuter();

template<class T> T&& MoveTemp(T& x) { return (T&&)x; }
template<class... A> UEAny MakeArrayView(A&&...);
template<class... A> UEAny MakeUniqueObjectName(A&&...);
inline uint32 RHIGetGPUFrameCycles(int = 0) { return 0; }
#define DLLEXPORT
#define DLLIMPORT

enum EStubFlags { RF_Transient = 1, RF_NoFlags = 0, LOAD_Quiet = 1, LOAD_NoWarn = 2, LOAD_None = 0 };
#define PI (3.1415926535897932f)
#define UE_PI (3.1415926535897932f)
#define UE_KINDA_SMALL_NUMBER (1.e-4f)
#define KINDA_SMALL_NUMBER (1.e-4f)
#define UE_SMALL_NUMBER (1.e-8f)
#define SMALL_NUMBER (1.e-8f)
#define UE_BIG_NUMBER (3.4e+38f)
#define BIG_NUMBER (3.4e+38f)
extern uint32 GRenderThreadTime, GRHIThreadTime, GGameThreadTime, GGPUFrameTime;
extern UEAny GRHIAdapterName;
template<class T> void Swap(T& a, T& b) { T t = a; a = b; b = t; }
template<class T, class... A> TUniquePtr<T> MakeUnique(A&&...);
template<class T> struct TArrayView { TArrayView(T*, int); };
template<class T> struct TSet : TArray<T> {};
struct FGuid { static FGuid NewGuid(); UEAny ToString() const; };
struct FArchive { long long TotalSize(); void Serialize(void*, long long); bool IsError() const; };
inline UEAny LexToString(long long);
enum EFileRead { FILEREAD_None = 0, FILEREAD_Silent = 2 };
struct IFileManager
{
	static IFileManager& Get();
	FArchive* CreateFileReader(const TCHAR*, unsigned = 0);
	bool MakeDirectory(const TCHAR*, bool = false);
	bool FileExists(const TCHAR*);
	bool Delete(const TCHAR*, bool = false, bool = false, bool = false);
	bool Move(const TCHAR* Dest, const TCHAR* Src, bool = true);
	template<class A> void FindFiles(A&, const TCHAR*, bool, bool);
};
extern UEAny LogTemp;
