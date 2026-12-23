// Copyright (c) Wojciech Figat. All rights reserved.

#include "StaticModel.h"
#include "Engine/Engine/Engine.h"
#include "Engine/Content/Deprecated.h"
#include "Engine/Graphics/GPUBuffer.h"
#include "Engine/Graphics/GPUBufferDescription.h"
#include "Engine/Graphics/GPUContext.h"
#include "Engine/Graphics/GPUDevice.h"
#include "Engine/Graphics/RenderTask.h"
#include "Engine/Graphics/Models/MeshDeformation.h"
#include "Engine/Graphics/Shaders/GPUVertexLayout.h"
#include "Engine/Serialization/Serialization.h"
#include "Engine/Level/Prefabs/PrefabManager.h"
#include "Engine/Level/Scene/Scene.h"
#include "Engine/Renderer/GlobalSignDistanceFieldPass.h"
#include "Engine/Renderer/GI/GlobalSurfaceAtlasPass.h"
#include "Engine/Utilities/Encryption.h"

#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Graphics/RenderView.h"
#include "Engine/Graphics/Textures/GPUTexture.h"
#include "Engine/Graphics/Textures/TextureData.h"
#include "Engine/Content/Assets/Model.h"
#endif

StaticModel::StaticModel(const SpawnParams& params)
    : ModelInstanceActor(params)
    , _scaleInLightmap(1.0f)
    , _boundsScale(1.0f)
    , _lodBias(0)
    , _forcedLod(-1)
    , _vertexColorsDirty(false)
    , _vertexColorsCount(0)
    , _sortOrder(0)
    , Model(this)
{
    _drawCategory = SceneRendering::SceneDrawAsync;
}

StaticModel::~StaticModel()
{
    for (int32 lodIndex = 0; lodIndex < _vertexColorsCount; lodIndex++)
        SAFE_DELETE_GPU_RESOURCE(_vertexColorsBuffer[lodIndex]);
    if (_deformation)
        Delete(_deformation);

#if USE_EDITOR
    SAFE_DELETE(_sdfDebugCache);
#endif

}

float StaticModel::GetScaleInLightmap() const
{
    return _scaleInLightmap;
}

void StaticModel::SetScaleInLightmap(float value)
{
    _scaleInLightmap = value;
}

float StaticModel::GetBoundsScale() const
{
    return _boundsScale;
}

void StaticModel::SetBoundsScale(float value)
{
    if (_boundsScale == value)
        return;

    _boundsScale = value;
    UpdateBounds();
}

DrawPass StaticModel::GetDrawModes() const
{
    return _drawModes;
}

void StaticModel::SetDrawModes(DrawPass value)
{
    if (_drawModes == value)
        return;
    _drawModes = value;
    if (_sceneRenderingKey != -1)
        GetSceneRendering()->UpdateActor(this, _sceneRenderingKey, ISceneRenderingListener::DrawModes);
}

int32 StaticModel::GetLODBias() const
{
    return _lodBias;
}

void StaticModel::SetLODBias(int32 value)
{
    _lodBias = static_cast<char>(Math::Clamp(value, -100, 100));
}

int32 StaticModel::GetForcedLOD() const
{
    return _forcedLod;
}

void StaticModel::SetForcedLOD(int32 value)
{
    _forcedLod = static_cast<char>(Math::Clamp(value, -1, 100));
}

int32 StaticModel::GetSortOrder() const
{
    return _sortOrder;
}

void StaticModel::SetSortOrder(int32 value)
{
    _sortOrder = (int8)Math::Clamp<int32>(value, MIN_int8, MAX_int8);
}

bool StaticModel::HasLightmap() const
{
    return Lightmap.TextureIndex != INVALID_INDEX;
}

void StaticModel::RemoveLightmap()
{
    Lightmap.TextureIndex = INVALID_INDEX;
}

MaterialBase* StaticModel::GetMaterial(int32 meshIndex, int32 lodIndex) const
{
    auto model = Model.Get();
    ASSERT(model &&
        Math::IsInRange(lodIndex, 0, model->GetLODsCount()) &&
        Math::IsInRange(meshIndex, 0, model->LODs[lodIndex].Meshes.Count()));
    const auto& mesh = model->LODs[lodIndex].Meshes[meshIndex];
    const auto materialSlotIndex = mesh.GetMaterialSlotIndex();
    MaterialBase* material = materialSlotIndex < Entries.Count() ? Entries[materialSlotIndex].Material.Get() : nullptr;
    return material ? material : model->MaterialSlots[materialSlotIndex].Material.Get();
}

Color32 StaticModel::GetVertexColor(int32 lodIndex, int32 meshIndex, int32 vertexIndex) const
{
    if (Model && !Model->WaitForLoaded() && _vertexColorsCount == Model->GetLODsCount())
    {
        if (lodIndex < 0 || lodIndex >= Model->GetLODsCount())
        {
            LOG(Warning, "Specified model LOD index {0} was out of range.", lodIndex);
            return Color32::Black;
        }

        int32 index = 0;
        const ModelLOD& lod = Model->LODs[lodIndex];
        auto& vertexColorsData = _vertexColorsData[lodIndex];
        if (vertexColorsData.Count() != lod.GetVertexCount())
            return Color32::Black;
        for (int32 i = 0; i < lod.Meshes.Count(); i++)
        {
            const Mesh& mesh = lod.Meshes[i];
            if (i == meshIndex)
            {
                if (vertexIndex < 0 || vertexIndex >= mesh.GetVertexCount())
                {
                    LOG(Warning, "Specified vertex index {3} was out of range. LOD{0} mesh {1} has {2}.", lodIndex, meshIndex, mesh.GetVertexCount(), vertexIndex);
                    return Color32::Black;
                }
                index += vertexIndex;
                return _vertexColorsData[lodIndex][index];
            }
            index += mesh.GetVertexCount();
        }

        LOG(Warning, "Specified model mesh index was out of range. LOD{0} mesh {1}.", lodIndex, meshIndex);
    }

    return Color32::Black;
}

void StaticModel::SetVertexColor(int32 lodIndex, int32 meshIndex, int32 vertexIndex, const Color32& color)
{
    if (!Model || Model->WaitForLoaded())
    {
        LOG(Warning, "Cannot set vertex color if model is missing or failed to load.");
        return;
    }

    if (lodIndex < 0 || lodIndex >= Model->GetLODsCount())
    {
        LOG(Warning, "Specified model LOD index {0} was out of range.", lodIndex);
        return;
    }

    if (_vertexColorsCount != Model->GetLODsCount())
    {
        // Initialize vertex colors data for all LODs
        RemoveVertexColors();
        _vertexColorsCount = Model->GetLODsCount();
        for (int32 i = 0; i < _vertexColorsCount; i++)
            _vertexColorsBuffer[i] = nullptr;
        _vertexColorsDirty = false;
    }

    int32 index = 0;
    const ModelLOD& lod = Model->LODs[lodIndex];
    auto& vertexColorsData = _vertexColorsData[lodIndex];
    if (vertexColorsData.Count() != lod.GetVertexCount())
    {
        vertexColorsData.Resize(lod.GetVertexCount());
        vertexColorsData.SetAll(Color32::Black);
    }
    for (int32 i = 0; i < lod.Meshes.Count(); i++)
    {
        const Mesh& mesh = lod.Meshes[i];
        if (i == meshIndex)
        {
            if (vertexIndex < 0 || vertexIndex >= mesh.GetVertexCount())
            {
                LOG(Warning, "Specified vertex index {3} was out of range. LOD{0} mesh {1} has {2}.", lodIndex, meshIndex, mesh.GetVertexCount(), vertexIndex);
                return;
            }
            index += vertexIndex;
            vertexColorsData[index] = color;
            _vertexColorsDirty = true;
            return;
        }
        index += mesh.GetVertexCount();
    }

    LOG(Warning, "Specified model mesh index was out of range. LOD{0} mesh {1}.", lodIndex, meshIndex);
}

bool StaticModel::HasVertexColors() const
{
    return _vertexColorsCount != 0;
}

void StaticModel::RemoveVertexColors()
{
    for (int32 lodIndex = 0; lodIndex < _vertexColorsCount; lodIndex++)
        _vertexColorsData[lodIndex].Resize(0);
    for (int32 lodIndex = 0; lodIndex < _vertexColorsCount; lodIndex++)
        SAFE_DELETE_GPU_RESOURCE(_vertexColorsBuffer[lodIndex]);
    _vertexColorsCount = 0;
    _vertexColorsDirty = false;
}

void StaticModel::OnAssetChanged(Asset* asset, void* caller)
{
#if USE_EDITOR
    if (_sdfBoundModel)
    {
        _sdfBoundModel->SDFChanged.Unbind<StaticModel, &StaticModel::OnModelSDFChanged>(this);
        _sdfBoundModel = nullptr;
    }
#endif

    if (_residencyChangedModel)
    {
        _residencyChangedModel = nullptr;
        Model->ResidencyChanged.Unbind<StaticModel, &StaticModel::OnModelResidencyChanged>(this);
    }
    RemoveVertexColors();
    Entries.Release();
    if (Model && !Model->IsLoaded())
        UpdateBounds();
    if (_deformation)
        _deformation->Clear();
    else if (!Model && _sceneRenderingKey != -1)
        GetSceneRendering()->RemoveActor(this, _sceneRenderingKey);
}

void StaticModel::OnAssetLoaded(Asset* asset, void* caller)
{
    Entries.SetupIfInvalid(Model);
    UpdateBounds();
    if (_sceneRenderingKey == -1 && _scene && _isActiveInHierarchy && _isEnabled && !_residencyChangedModel)
    {
        // Register for rendering but once the model has any LOD loaded
        if (Model->GetLoadedLODs() == 0)
        {
            _residencyChangedModel = Model;
            _residencyChangedModel->ResidencyChanged.Bind<StaticModel, &StaticModel::OnModelResidencyChanged>(this);
        }
        else
        {
            GetSceneRendering()->AddActor(this, _sceneRenderingKey);
        }
    }

#if USE_EDITOR
    if (Model)
    {
        if (_sdfBoundModel != Model)
        {
            if (_sdfBoundModel)
                _sdfBoundModel->SDFChanged.Unbind<StaticModel, &StaticModel::OnModelSDFChanged>(this);
            Model->SDFChanged.Bind<StaticModel, &StaticModel::OnModelSDFChanged>(this);
            _sdfBoundModel = Model;
        }
    }
#endif

}

void StaticModel::OnModelResidencyChanged()
{
    if (_sceneRenderingKey == -1 && _scene && Model && Model->GetLoadedLODs() > 0 && _residencyChangedModel)
    {
        GetSceneRendering()->AddActor(this, _sceneRenderingKey);
        _residencyChangedModel->ResidencyChanged.Unbind<StaticModel, &StaticModel::OnModelResidencyChanged>(this);
        _residencyChangedModel = nullptr;
    }
}

void StaticModel::UpdateBounds()
{
    const auto model = Model.Get();
    if (model && model->IsLoaded() && model->LODs.Count() != 0)
    {
        Transform transform = _transform;
        transform.Scale *= _boundsScale;
        _box = model->LODs[0].GetBox(transform, _deformation);
    }
    else
    {
        _box = BoundingBox(_transform.Translation);
    }
    BoundingSphere::FromBox(_box, _sphere);
    if (_sceneRenderingKey != -1)
        GetSceneRendering()->UpdateActor(this, _sceneRenderingKey, ISceneRenderingListener::Bounds);
}

void StaticModel::FlushVertexColors()
{
    RenderContext::GPULocker.Lock();
    for (int32 lodIndex = 0; lodIndex < _vertexColorsCount; lodIndex++)
    {
        auto& vertexColorsData = _vertexColorsData[lodIndex];
        auto& vertexColorsBuffer = _vertexColorsBuffer[lodIndex];
        if (vertexColorsData.HasItems())
        {
            const uint32 size = vertexColorsData.Count() * sizeof(Color32);
            if (!vertexColorsBuffer)
                vertexColorsBuffer = GPUDevice::Instance->CreateBuffer(TEXT("VertexColors"));
            if (vertexColorsBuffer->GetSize() != size)
            {
                auto layout = GPUVertexLayout::Get({{ VertexElement::Types::Color, 2, 0, 0, PixelFormat::R8G8B8A8_UNorm }});
                if (vertexColorsBuffer->Init(GPUBufferDescription::Vertex(layout, sizeof(Color32), vertexColorsData.Count(), nullptr)))
                    break;
            }
            GPUDevice::Instance->GetMainContext()->UpdateBuffer(vertexColorsBuffer, vertexColorsData.Get(), size);
        }
        else
        {
            SAFE_DELETE_GPU_RESOURCE(vertexColorsBuffer);
        }
    }
    RenderContext::GPULocker.Unlock();
}

void StaticModel::OnAssetUnloaded(Asset* asset, void* caller)
{
}

bool StaticModel::HasContentLoaded() const
{
    return (Model == nullptr || Model->IsLoaded()) && Entries.HasContentLoaded();
}

void StaticModel::Draw(RenderContext& renderContext)
{
    if (!Model || !Model->IsLoaded() || !Model->CanBeRendered())
        return;
    if (renderContext.View.Pass == DrawPass::GlobalSDF)
    {
        if (EnumHasAnyFlags(_drawModes, DrawPass::GlobalSDF) && Model->SDF.Texture)
            GlobalSignDistanceFieldPass::Instance()->RasterizeModelSDF(this, Model->SDF, _transform, _box);
        return;
    }
    if (renderContext.View.Pass == DrawPass::GlobalSurfaceAtlas)
    {
        if (EnumHasAnyFlags(_drawModes, DrawPass::GlobalSurfaceAtlas) && Model->SDF.Texture)
            GlobalSurfaceAtlasPass::Instance()->RasterizeActor(this, this, _sphere, _transform, Model->LODs.Last().GetBox());
        return;
    }
    ACTOR_GET_WORLD_MATRIX(this, view, world);
    GEOMETRY_DRAW_STATE_EVENT_BEGIN(_drawState, world);
    if (_vertexColorsDirty)
        FlushVertexColors();

    Mesh::DrawInfo draw;
    draw.Buffer = &Entries;
    draw.World = &world;
    draw.DrawState = &_drawState;
    draw.Deformation = _deformation;
    draw.Lightmap = _scene ? _scene->LightmapsData.GetReadyLightmap(Lightmap.TextureIndex) : nullptr;
    draw.LightmapUVs = &Lightmap.UVsArea;
    draw.Flags = _staticFlags;
    draw.DrawModes = _drawModes;
    draw.Bounds = _sphere;
    draw.Bounds.Center -= renderContext.View.Origin;
    draw.PerInstanceRandom = GetPerInstanceRandom();
    draw.LODBias = _lodBias;
    draw.ForcedLOD = _forcedLod;
    draw.SortOrder = _sortOrder;
    draw.VertexColors = _vertexColorsCount ? _vertexColorsBuffer : nullptr;
    draw.SetStencilValue(_layer);
#if USE_EDITOR
    if (HasStaticFlag(StaticFlags::Lightmap))
        draw.LightmapScale = _scaleInLightmap;
#endif

    Model->Draw(renderContext, draw);

    GEOMETRY_DRAW_STATE_EVENT_END(_drawState, world);
}

void StaticModel::Draw(RenderContextBatch& renderContextBatch)
{
    if (!Model || !Model->IsLoaded())
        return;
    const RenderContext& renderContext = renderContextBatch.GetMainContext();
    ACTOR_GET_WORLD_MATRIX(this, view, world);
    GEOMETRY_DRAW_STATE_EVENT_BEGIN(_drawState, world);
    if (_vertexColorsDirty)
        FlushVertexColors();

    Mesh::DrawInfo draw;
    draw.Buffer = &Entries;
    draw.World = &world;
    draw.DrawState = &_drawState;
    draw.Deformation = _deformation;
    draw.Lightmap = _scene ? _scene->LightmapsData.GetReadyLightmap(Lightmap.TextureIndex) : nullptr;
    draw.LightmapUVs = &Lightmap.UVsArea;
    draw.Flags = _staticFlags;
    draw.DrawModes = _drawModes;
    draw.Bounds = _sphere;
    draw.Bounds.Center -= renderContext.View.Origin;
    draw.PerInstanceRandom = GetPerInstanceRandom();
    draw.LODBias = _lodBias;
    draw.ForcedLOD = _forcedLod;
    draw.SortOrder = _sortOrder;
    draw.VertexColors = _vertexColorsCount ? _vertexColorsBuffer : nullptr;
    draw.SetStencilValue(_layer);
#if USE_EDITOR
    if (HasStaticFlag(StaticFlags::Lightmap))
        draw.LightmapScale = _scaleInLightmap;
#endif

    Model->Draw(renderContextBatch, draw);

    GEOMETRY_DRAW_STATE_EVENT_END(_drawState, world);
}

bool StaticModel::IntersectsItself(const Ray& ray, Real& distance, Vector3& normal)
{
    bool result = false;
    if (Model != nullptr && Model->IsLoaded())
    {
        Mesh* mesh;
        Matrix world;
        GetLocalToWorldMatrix(world);
        result = Model->Intersects(ray, world, distance, normal, &mesh);
    }
    return result;
}

void StaticModel::Serialize(SerializeStream& stream, const void* otherObj)
{
    // Base
    ModelInstanceActor::Serialize(stream, otherObj);

    SERIALIZE_GET_OTHER_OBJ(StaticModel);

    SERIALIZE_MEMBER(ScaleInLightmap, _scaleInLightmap);
    SERIALIZE_MEMBER(BoundsScale, _boundsScale);
    SERIALIZE(Model);
    SERIALIZE_MEMBER(LODBias, _lodBias);
    SERIALIZE_MEMBER(ForcedLOD, _forcedLod);
    SERIALIZE_MEMBER(SortOrder, _sortOrder);
    SERIALIZE_MEMBER(DrawModes, _drawModes);

    if (HasLightmap()
#if USE_EDITOR
        && !PrefabManager::IsCreatingPrefab
#endif
    )
    {
        stream.JKEY("LightmapIndex");
        stream.Int(Lightmap.TextureIndex);

        stream.JKEY("LightmapArea");
        stream.Rectangle(Lightmap.UVsArea);
    }

    SERIALIZE_MEMBER(Buffer, Entries);

    if (_vertexColorsCount)
    {
        stream.JKEY("VertexColors");
        stream.StartArray();
        Array<char> encodedData;
        for (int32 lodIndex = 0; lodIndex < _vertexColorsCount; lodIndex++)
        {
            auto& vertexColorsData = _vertexColorsData[lodIndex];
            if (vertexColorsData.HasItems())
            {
                const int32 size = vertexColorsData.Count() * sizeof(Color32);
                Encryption::Base64Encode((byte*)vertexColorsData.Get(), size, encodedData);
                stream.String(encodedData.Get(), encodedData.Count());
            }
            else
            {
                stream.String("", 0);
            }
        }
        stream.EndArray();
    }
}

void StaticModel::Deserialize(DeserializeStream& stream, ISerializeModifier* modifier)
{
    // Base
    ModelInstanceActor::Deserialize(stream, modifier);

    DESERIALIZE_MEMBER(ScaleInLightmap, _scaleInLightmap);
    DESERIALIZE_MEMBER(BoundsScale, _boundsScale);
    DESERIALIZE(Model);
    DESERIALIZE_MEMBER(LODBias, _lodBias);
    DESERIALIZE_MEMBER(ForcedLOD, _forcedLod);
    DESERIALIZE_MEMBER(SortOrder, _sortOrder);
    DESERIALIZE_MEMBER(DrawModes, _drawModes);
    DESERIALIZE_MEMBER(LightmapIndex, Lightmap.TextureIndex);
    DESERIALIZE_MEMBER(LightmapArea, Lightmap.UVsArea);
    DESERIALIZE_MEMBER(Buffer, Entries);

    {
        const auto member = stream.FindMember("VertexColors");
        if (member != stream.MemberEnd() && member->value.IsArray())
        {
            // TODO: don't stall but just check the length of the loaded vertex colors arrays size later when asset gets loaded
            if (Model && !Model->WaitForLoaded())
            {
                RemoveVertexColors();
                auto& array = member->value;
                _vertexColorsCount = array.Size();
                Array<byte> decodedData;
                if (_vertexColorsCount == Model->GetLODsCount())
                {
                    for (int32 lodIndex = 0; lodIndex < _vertexColorsCount; lodIndex++)
                    {
                        _vertexColorsBuffer[lodIndex] = nullptr;
                        auto& vertexColorsData = _vertexColorsData[lodIndex];
                        vertexColorsData.Clear();
                        auto& v = array[lodIndex];
                        if (v.IsString())
                        {
                            Encryption::Base64Decode(v.GetString(), v.GetStringLength(), decodedData);
                            const int32 length = decodedData.Count() / sizeof(Color32);
                            vertexColorsData.Resize(length);
                            Platform::MemoryCopy(vertexColorsData.Get(), decodedData.Get(), decodedData.Count());
                        }
                    }
                }
                else
                {
                    LOG(Error, "Loaded vertex colors data for {0} has different size than the model {1} LODs count.", ToString(), Model->ToString());
                }
                _vertexColorsDirty = true;
            }
        }
    }

    // [Deprecated on 11.10.2019, expires on 11.10.2020]
    if (modifier->EngineBuild <= 6187)
    {
        const auto member = stream.FindMember("HiddenShadow");
        if (member != stream.MemberEnd() && member->value.IsBool() && member->value.GetBool())
        {
            MARK_CONTENT_DEPRECATED();
            _drawModes = DrawPass::Depth;
        }
    }
    // [Deprecated on 07.02.2022, expires on 07.02.2024]
    if (modifier->EngineBuild <= 6330)
    {
        MARK_CONTENT_DEPRECATED();
        _drawModes |= DrawPass::GlobalSDF;
    }
    // [Deprecated on 27.04.2022, expires on 27.04.2024]
    if (modifier->EngineBuild <= 6331)
    {
        MARK_CONTENT_DEPRECATED();
        _drawModes |= DrawPass::GlobalSurfaceAtlas;
    }

    {
        const auto member = stream.FindMember("RenderPasses");
        if (member != stream.MemberEnd() && member->value.IsInt())
        {
            _drawModes = (DrawPass)member->value.GetInt();
        }
    }
}

const Span<MaterialSlot> StaticModel::GetMaterialSlots() const
{
    const auto model = Model.Get();
    if (model && !model->WaitForLoaded())
        return ToSpan(model->MaterialSlots);
    return Span<MaterialSlot>();
}

MaterialBase* StaticModel::GetMaterial(int32 entryIndex)
{
    if (!Model || Model->WaitForLoaded())
        return nullptr;
    CHECK_RETURN(entryIndex >= 0 && entryIndex < Model->MaterialSlots.Count(), nullptr);
    MaterialBase* material = entryIndex < Entries.Count() ? Entries[entryIndex].Material.Get() : nullptr;
    if (!material)
    {
        material = Model->MaterialSlots[entryIndex].Material.Get();
        if (!material)
            material = GPUDevice::Instance->GetDefaultMaterial();
    }
    return material;
}

ModelBase* StaticModel::GetModel()
{
    return Model.Get();
}

bool StaticModel::IntersectsEntry(int32 entryIndex, const Ray& ray, Real& distance, Vector3& normal)
{
    auto model = Model.Get();
    if (!model || !model->IsInitialized() || model->GetLoadedLODs() == 0)
        return false;

    // Find mesh in the highest loaded LOD that is using the given material slot index and ray hits it
    auto& meshes = model->LODs[model->HighestResidentLODIndex()].Meshes;
    for (int32 i = 0; i < meshes.Count(); i++)
    {
        const auto& mesh = meshes[i];
        if (mesh.GetMaterialSlotIndex() == entryIndex && mesh.Intersects(ray, _transform, distance, normal))
            return true;
    }

    distance = 0;
    normal = Vector3::Up;
    return false;
}

bool StaticModel::IntersectsEntry(const Ray& ray, Real& distance, Vector3& normal, int32& entryIndex)
{
    auto model = Model.Get();
    if (!model || !model->IsInitialized() || model->GetLoadedLODs() == 0)
        return false;

    // Find mesh in the highest loaded LOD that is using the given material slot index and ray hits it
    bool result = false;
    Real closest = MAX_Real;
    Vector3 closestNormal = Vector3::Up;
    int32 closestEntry = -1;
    auto& meshes = model->LODs[model->HighestResidentLODIndex()].Meshes;
    for (int32 i = 0; i < meshes.Count(); i++)
    {
        // Test intersection with mesh and check if is closer than previous
        const auto& mesh = meshes[i];
        Real dst;
        Vector3 nrm;
        if (mesh.Intersects(ray, _transform, dst, nrm) && dst < closest)
        {
            result = true;
            closest = dst;
            closestNormal = nrm;
            closestEntry = mesh.GetMaterialSlotIndex();
        }
    }

    distance = closest;
    normal = closestNormal;
    entryIndex = closestEntry;
    return result;
}

bool StaticModel::GetMeshData(const MeshReference& ref, MeshBufferType type, BytesContainer& result, int32& count, GPUVertexLayout** layout) const
{
    count = 0;
    if (ref.LODIndex < 0 || ref.MeshIndex < 0)
        return true;
    const auto model = Model.Get();
    if (!model || model->WaitForLoaded())
        return true;
    auto& lod = model->LODs[Math::Min(ref.LODIndex, model->LODs.Count() - 1)];
    auto& mesh = lod.Meshes[Math::Min(ref.MeshIndex, lod.Meshes.Count() - 1)];
    return mesh.DownloadDataCPU(type, result, count, layout);
}

MeshBase* StaticModel::GetMesh(const MeshReference& ref) const
{
    const auto model = Model.Get();
    if (!model || model->WaitForLoaded())
        return nullptr;
    auto& lod = model->LODs[Math::Min(ref.LODIndex, model->LODs.Count() - 1)];
    auto& mesh = lod.Meshes[Math::Min(ref.MeshIndex, lod.Meshes.Count() - 1)];
    return &mesh;
}

MeshDeformation* StaticModel::GetMeshDeformation() const
{
    if (!_deformation)
        _deformation = New<MeshDeformation>();
    return _deformation;
}

void StaticModel::OnEnable()
{
    // If model is set and loaded but we still don't have residency registered do it here (eg. model is streaming LODs right now)
    if (_scene && _sceneRenderingKey == -1 && !_residencyChangedModel && Model && Model->IsLoaded())
    {
        // Register for rendering but once the model has any LOD loaded
        if (Model->GetLoadedLODs() == 0)
        {
            _residencyChangedModel = Model;
            _residencyChangedModel->ResidencyChanged.Bind<StaticModel, &StaticModel::OnModelResidencyChanged>(this);
        }
        else
        {
            GetSceneRendering()->AddActor(this, _sceneRenderingKey);
        }
    }

    // Skip ModelInstanceActor (add to SceneRendering manually)
    Actor::OnEnable();
}

void StaticModel::OnDisable()
{
    // Skip ModelInstanceActor (add to SceneRendering manually)
    Actor::OnDisable();

    if (_sceneRenderingKey != -1)
    {
        GetSceneRendering()->RemoveActor(this, _sceneRenderingKey);
    }
    if (_residencyChangedModel)
    {
        _residencyChangedModel->ResidencyChanged.Unbind<StaticModel, &StaticModel::OnModelResidencyChanged>(this);
        _residencyChangedModel = nullptr;
    }
}

void StaticModel::WaitForModelLoad()
{
    if (Model)
        Model->WaitForLoaded();
}



#if USE_EDITOR

#include "Engine/Threading/ThreadPoolTask.h"
#include "Engine/Content/AssetReference.h"
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Content/Assets/Model.h"
#include "Engine/Tools/ModelTool/ModelTool.h"

const float SDF_POINT_RADIUS_SCALE = 0.005f;
const Color SDF_COLOR_ZERO = Color(1.0f, 1.0f, 0.0f, 1.0f);
const Color SDF_COLOR_POSITIVE = Color(1.0f, 0.0f, 0.0f, 1.0f);
const Color SDF_COLOR_NEGATIVE = Color(0.0f, 0.0f, 1.0f, 1.0f);
const int32 SDF_SAMPLE_DIVISOR = 16;
const bool SDF_DEPTH_TEST = true;
const float SDF_POSITIVE_RANGE = 10.0f;
const float SDF_NEGATIVE_RANGE = 10.0f; // 或 20.0f


bool gShowModelSDF = true;
void StaticModel::SetShowModelSDF(bool value)
{
    gShowModelSDF = value;
}

bool StaticModel::GetShowModelSDF()
{
    return gShowModelSDF;
}

class SDFDownloadTask : public ThreadPoolTask
{
private:
    AssetReference<Model> _model;
    GPUTexture* _texture;
    TextureData* _result;
    int32 _generation;

public:
    SDFDownloadTask(Model* model, GPUTexture* texture, TextureData* result, int32 generation)
        : _model(model)
        , _texture(texture)
        , _result(result)
        , _generation(generation)
    {
    }

protected:
    bool Run() override
    {
        if (!_texture || !_result)
            return true;
        const bool failed = _texture->DownloadData(*_result);
        LOG(Info, "SDF Download: failed={0}, staging={1}, depth={2}, format={3}, items={4}, w={5}, h={6}, d={7}",
            failed, _texture->IsStaging(), _texture->Depth(), (int32)_texture->Format(),
            _result->Items.Count(), _result->Width, _result->Height, _result->Depth);
        if (_result->Items.HasItems() && _result->Items[0].Mips.HasItems())
        {
            const auto& mip = _result->Items[0].Mips[0];
            LOG(Info, "SDF Mip: dataLen={0}, rowPitch={1}, depthPitch={2}, lines={3}",
                mip.Data.Length(), mip.RowPitch, mip.DepthPitch, mip.Lines);
        }
        return failed;
    }

    void OnEnd() override
    {
        ThreadPoolTask::OnEnd();
    }
};

struct StaticModel::SDFDebugCache
{
    byte* Data = nullptr;
    int32 DataSize = 0;
    int32 Width = 0;
    int32 Height = 0;
    int32 Depth = 0;
    uint32 RowPitch = 0;
    uint32 SlicePitch = 0;
    PixelFormat Format = PixelFormat::Unknown;

    GPUTexture* Texture = nullptr;
    TextureData* GpuData = nullptr;
    bool Pending = false;
    bool Failed = false;
    bool WaitingForTexture = false;
    int32 Generation = 0;
    SDFDownloadTask* Task = nullptr;

    void Reset()
    {
        if (Task)
        {
            Task->Cancel();
            Task = nullptr;
        }
        SAFE_DELETE(GpuData);
        if (Data)
        {
            Allocator::Free(Data);
            Data = nullptr;
        }
        DataSize = 0;
        Width = Height = Depth = 0;
        RowPitch = SlicePitch = 0;
        Format = PixelFormat::Unknown;
        Texture = nullptr;
        Pending = false;
        Failed = false;
        WaitingForTexture = false;
        Generation++;
    }

    ~SDFDebugCache()
    {
        Reset();
    }
};

void StaticModel::OnModelSDFChanged()
{
    LOG(Info, "OnModelSDFChanged this={0}, model={1}", (uint64)this, (uint64)Model.Get());
    if (!_sdfDebugCache)
        _sdfDebugCache = New<SDFDebugCache>();
    SDFDebugCache* cache = _sdfDebugCache;
    cache->Reset();

    auto* model = Model.Get();
    if (!model || !model->IsLoaded())
        return;

    auto chunk = model->GetChunk(15);
    if (!chunk || chunk->IsMissing() || chunk->Data.Length() < (int32)(sizeof(int32) + sizeof(ModelSDFHeader)))
        return;

    const byte* raw = chunk->Data.Get();
    const int32 rawSize = chunk->Data.Length();
    int32 offset = 0;

    // 跳过 Version
    int32 version;
    Platform::MemoryCopy(&version, raw + offset, sizeof(int32));
    offset += sizeof(int32);

    ModelSDFHeader header;
    Platform::MemoryCopy(&header, raw + offset, sizeof(ModelSDFHeader));
    offset += sizeof(ModelSDFHeader);

    LOG(Info, "SDF CPU: version={0}, mips={1}, w={2}, h={3}, d={4}, format={5}, maxDist={6}",
        version, header.MipLevels, header.Width, header.Height, header.Depth, (int32)header.Format, header.MaxDistance);

    if (header.MipLevels <= 0 || header.Width <= 0 || header.Height <= 0 || header.Depth <= 0)
        return;

    for (int32 i = 0; i < header.MipLevels; i++)
    {
        if (offset + (int32)sizeof(ModelSDFMip) > rawSize)
            return;
        ModelSDFMip mip;
        Platform::MemoryCopy(&mip, raw + offset, sizeof(ModelSDFMip));
        offset += sizeof(ModelSDFMip);

        const int32 mipW = Math::Max(1, header.Width >> mip.MipIndex);
        const int32 mipH = Math::Max(1, header.Height >> mip.MipIndex);
        const int32 mipD = Math::Max(1, header.Depth >> mip.MipIndex);
        const int32 mipDataSize = (int32)mip.SlicePitch;

        if (mipDataSize <= 0 || offset + mipDataSize > rawSize)
            return;

        if (mip.MipIndex == 0)
        {
            cache->Width = mipW;
            cache->Height = mipH;
            cache->Depth = mipD;
            cache->RowPitch = mip.RowPitch;
            cache->SlicePitch = mip.SlicePitch / (uint32)mipD;
            cache->Format = header.Format;
            cache->DataSize = mipDataSize;
            cache->Data = (byte*)Allocator::Allocate(mipDataSize);
            Platform::MemoryCopy(cache->Data, raw + offset, mipDataSize);
            break;
        }

        offset += mipDataSize;
    }
}

void StaticModel::OnDebugDrawSelected()
{
    // 开关关闭则不绘制 SDF 点云
    if (!gShowModelSDF) return;
    ModelInstanceActor::OnDebugDrawSelected();

    auto* model = Model.Get();
    if (!model || !model->IsLoaded())
        return;

    if (!model->SDF.Texture)
    {
        DEBUG_DRAW_WIRE_SPHERE(_sphere, Color::Red, 0, false);
        return;
    }

    if (!_sdfDebugCache)
        _sdfDebugCache = New<SDFDebugCache>();
    SDFDebugCache* cache = _sdfDebugCache;

    // cache 为空才走 GPU 下载
    if (!cache->Data)
    {
        if (cache->Texture != model->SDF.Texture)
        {
            cache->Reset();
            cache->Texture = model->SDF.Texture;
            cache->WaitingForTexture = true;
        }

        if (cache->WaitingForTexture)
        {
            if (!model->SDF.Texture->HasResidentMip())
            {
                DEBUG_DRAW_WIRE_SPHERE(_sphere, Color::Yellow, 0, false);
                return;
            }
            cache->WaitingForTexture = false;
            cache->Pending = true;

            TextureData* td = New<TextureData>();
            cache->GpuData = td;
            cache->Task = New<SDFDownloadTask>(model, model->SDF.Texture, td, cache->Generation);
            cache->Task->Start();
        }

        if (cache->Pending)
        {
            if (cache->Task && cache->Task->IsEnded())
            {
                const bool failed = cache->Task->IsFailed() || cache->Task->IsCanceled();
                cache->Task = nullptr;
                cache->Pending = false;

                if (failed || !cache->GpuData)
                {
                    cache->Failed = true;
                }
                else
                {
                    const auto& d = *cache->GpuData;
                    const bool valid = d.Items.HasItems()
                        && d.Width > 0 && d.Height > 0 && d.Depth > 0
                        && d.Items[0].Mips.HasItems()
                        && d.Items[0].Mips[0].Data.Length() > 0;
                    if (valid)
                    {
                        const auto& mip = d.Items[0].Mips[0];
                        cache->Width = d.Width;
                        cache->Height = d.Height;
                        cache->Depth = d.Depth;
                        cache->RowPitch = mip.RowPitch;
                        cache->SlicePitch = mip.DepthPitch;
                        cache->Format = d.Format;
                        cache->DataSize = mip.Data.Length();
                        cache->Data = (byte*)Allocator::Allocate(cache->DataSize);
                        Platform::MemoryCopy(cache->Data, mip.Data.Get(), cache->DataSize);
                        SAFE_DELETE(cache->GpuData);
                    }
                    cache->Failed = !valid;
                }
            }
            else
            {
                DEBUG_DRAW_WIRE_SPHERE(_sphere, Color::Yellow, 0, false);
                return;
            }
        }

        if (cache->Failed || !cache->Data)
        {
            DEBUG_DRAW_WIRE_SPHERE(_sphere, Color::Red, 0, false);
            return;
        }
    }

    const auto& sdf = model->SDF;
    const int32 width = cache->Width;
    const int32 height = cache->Height;
    const int32 depth = cache->Depth;
    if (width <= 0 || height <= 0 || depth <= 0)
        return;

    const bool is16Bit = cache->Format == PixelFormat::R16_UNorm;
    const int32 bytesPerPixel = is16Bit ? 2 : 1;
    const byte* data = cache->Data;
    if (!data)
        return;

    const uint32 rowPitch = cache->RowPitch;
    const uint32 depthPitch = cache->SlicePitch;

    const float maxDist = sdf.MaxDistance;
    if (maxDist <= 0.0f)
        return;

    const Matrix world = _transform.GetWorld();
    const Vector3 scale = _transform.Scale.GetAbsolute();
    const float maxScale = Math::Max(scale.X, Math::Max(scale.Y, scale.Z));
    const int32 step = Math::Max(1, width / SDF_SAMPLE_DIVISOR);
    const float radius = Math::Max(sdf.LocalBoundsMax.X - sdf.LocalBoundsMin.X,
        Math::Max(sdf.LocalBoundsMax.Y - sdf.LocalBoundsMin.Y, sdf.LocalBoundsMax.Z - sdf.LocalBoundsMin.Z))
        * SDF_POINT_RADIUS_SCALE * maxScale;

    const float invW = 1.0f / (float)Math::Max(1, width - 1);
    const float invH = 1.0f / (float)Math::Max(1, height - 1);
    const float invD = 1.0f / (float)Math::Max(1, depth - 1);

    for (int32 z = 0; z < depth; z += step)
    {
        const byte* slice = data + (uint64)z * depthPitch;
        const float u = (float)z * invD;

        for (int32 y = 0; y < height; y += step)
        {
            const byte* row = slice + (uint64)y * rowPitch;
            const float v = (float)y * invH;

            for (int32 x = 0; x < width; x += step)
            {
                float normalized;
                if (is16Bit)
                {
                    const uint16 raw = *(const uint16*)(row + x * bytesPerPixel);
                    normalized = (float)raw / 65535.0f;
                }
                else
                {
                    normalized = (float)row[x] / 255.0f;
                }

                const float distance = (normalized * 2.0f - 1.0f) * maxDist;

                Color color;
                if (distance > 0.0f)
                {
                    const float t = Math::Saturate(distance / SDF_POSITIVE_RANGE);
                    color = Color::Lerp(SDF_COLOR_ZERO, SDF_COLOR_POSITIVE, t);
                }
                else if (distance < 0.0f)
                {
                    const float t = Math::Saturate(-distance / SDF_NEGATIVE_RANGE);
                    color = Color::Lerp(SDF_COLOR_ZERO, SDF_COLOR_NEGATIVE, t);
                }
                else
                {
                    color = SDF_COLOR_ZERO;
                }

                const Vector3 uvw(
                    (float)x * invW,
                    v,
                    u);
                const Vector3 localPos = (uvw - sdf.LocalToUVWAdd) / sdf.LocalToUVWMul;
                const Vector3 worldPos = Vector3::Transform(localPos, world);

                DEBUG_DRAW_POINT(worldPos, radius, color, 0, SDF_DEPTH_TEST);
            }
        }
    }
}

#endif
