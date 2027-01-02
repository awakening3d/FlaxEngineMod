#include "Metaball.h"
#include "MetaballBall.h"
#include "MetaballCapsule.h"
#include "MetaballEllipsoid.h"
#include "MetaballCube.h"
#include "MetaballPlane.h"
#include "Engine/Level/Scene/Scene.h"
#include "Engine/Serialization/Serialization.h"
#include "Engine/Particles/MetaballFieldSampler.h"
#include "MetaballFieldGpuSource.h"

// 全局场源：所有 Metaball actor 共用，最后激活 / 显式设置的那个生效
static MetaballFieldGpuSource _gpuSource;


#if USE_EDITOR
#include "Engine/Debug/DebugDraw.h"
#include "Engine/Level/Actors/StaticModel.h"
#endif

Metaball::Metaball(const SpawnParams& params)
    : Actor(params)
{
    _field = New<MetaballField>();
}

Metaball::~Metaball()
{
    // 只有当前全局场确实属于自己时才摘掉，避免覆盖别人的场
    if (_gpuSource.GetField() == _field)
        MetaballFieldSampler::Active = nullptr;
    Delete(_field);
    _field = nullptr;
}


void Metaball::SetThreshold(float value)
{
    if (_field != nullptr)
        _field->Threshold = value;
}

void Metaball::SetUseActorTransform(bool value)
{
    // 只影响查询怎么把世界点转进来，field 里的数据本身不变，不需要 MarkDirty
    _useActorTransform = value;
}

Vector3 Metaball::WorldToFieldPoint(const Vector3& worldPoint) const
{
    return _useActorTransform ? GetTransform().WorldToLocal(worldPoint) : worldPoint;
}

BoundingBox Metaball::FieldToWorldBounds(const BoundingBox& box) const
{
    return _useActorTransform ? box * GetTransform().GetWorld() : box;
}

// ==================== 元素管理 ====================

MetaballElement* Metaball::AddElement(MetaballElementType type)
{
    MetaballElement* elem = nullptr;
    switch (type)
    {
    case MetaballElementType::Ball:      elem = New<MetaballBall>();      break;
    case MetaballElementType::Capsule:   elem = New<MetaballCapsule>();   break;
    case MetaballElementType::Ellipsoid: elem = New<MetaballEllipsoid>(); break;
    case MetaballElementType::Cube:      elem = New<MetaballCube>();      break;
    case MetaballElementType::Plane:     elem = New<MetaballPlane>();     break;
    }
    if (elem)
        _field->AddElement(elem);
    return elem;
}

bool Metaball::RemoveElement(int32 index)
{
    return _field->RemoveElement(index);
}

bool Metaball::RemoveElement(MetaballElement* element)
{
    if (element == nullptr)
        return false;

    const int32 index = _field->GetElements().Find(element);
    return index != -1 && _field->RemoveElement(index);
}

void Metaball::ClearElements()
{
    _field->ClearElements();
}

int32 Metaball::GetElementCount() const
{
    return _field->GetElementCount();
}

MetaballElement* Metaball::GetElement(int32 index) const
{
    return _field->GetElement(index);
}

void Metaball::MarkDirty()
{
    _field->MarkDirty();
}

// ==================== 查询 ====================

void Metaball::PrepareIfDirty() const
{
    // 脏标记在场里，未脏时零开销；不碰全局场（全局场只由 OnEnable / OnDisable / SetToGlobalField 决定）
    _field->PrepareIfDirty();
}

bool Metaball::IsInside(const Vector3& worldPoint) const
{
    PrepareIfDirty();
    return _field->IsInside(WorldToFieldPoint(worldPoint));
}

float Metaball::EvaluateField(const Vector3& worldPoint) const
{
    PrepareIfDirty();
    return _field->EvaluateField(WorldToFieldPoint(worldPoint));
}

const MetaballField* Metaball::GetField() const
{
    PrepareIfDirty();
    return _field;
}

void Metaball::SetToGlobalField(bool bNullField)
{
    if (bNullField)
    {
        _gpuSource.SetField(nullptr);
        MetaballFieldSampler::Active = nullptr;
        return;
    }

    PrepareIfDirty();                 // 保证 _field 已重建（数据未脏时直接返回）
    _gpuSource.SetField(_field);
    MetaballFieldSampler::Active = &_gpuSource;
}

float Metaball::SampleGlobalField(const Vector3& worldPosition)
{
    // 直接取全局场源里的 field：走原有 CPU 求值（无 64 元素上限，bounds + 哈希网格剪枝）
    MetaballField* field = _gpuSource.GetField();
    if (field == nullptr)
        return 0.0f;                  // 没有全局场

    field->PrepareIfDirty();          // 数据没变时直接返回

    // 与粒子节点同约定：返回值 = 场值 − Threshold，>0 表示在内部
    return field->EvaluateField(worldPosition) - field->Threshold;
}

// ==================== Actor ====================

void Metaball::OnEnable()
{
    Actor::OnEnable();

    // 进场景即准备好：元素数据反序列化完成后立即建 AABB/网格，并把场挂给粒子采样
    _field->MarkDirty();              // 进场景强制重建（元素可能被编辑器直接改过而没置脏）
    PrepareIfDirty();
    SetToGlobalField();
}

void Metaball::OnDisable()
{
    // 失活时把场从粒子采样上摘掉（只有当前全局场确实属于自己时才摘，避免覆盖别人的场）
    if (_gpuSource.GetField() == _field)
    {
        _gpuSource.SetField(nullptr);
        MetaballFieldSampler::Active = nullptr;
    }

    Actor::OnDisable();
}

void Metaball::OnTransformChanged()
{
    Actor::OnTransformChanged();

    // 语义：元素的 Position/Rotation/Scale 始终是场空间的坐标，field 内部只用元素自身的变换。
    // 是否叠加 Actor Transform 由 _useActorTransform 决定，开关只在查询转发处换算，场数据不变，
    // 所以变换改了也不用 MarkDirty。
}

#if USE_EDITOR
BoundingBox Metaball::GetEditorBox() const
{
    return GetFamilyBounds();
}

void Metaball::DrawElementWires()
{
    if (_field == nullptr || _field->GetElements().IsEmpty())
        return;

    PrepareIfDirty();

    // 线框跟着和查询同一套约定：启用 actor 变换时才把 actor 的 Transform 传下去
    const Transform transform = GetTransform();
    const Transform* parentTransform = _useActorTransform ? &transform : nullptr;
    for (const MetaballElement* elem : _field->GetElements())
    {
        if (elem != nullptr)
            elem->DebugDraw(parentTransform, _field->Threshold);
    }
}

void Metaball::OnDebugDraw()
{
    Actor::OnDebugDraw();

    // drawScenes == true 时才会走到这里：未选中也能看到线框
    DrawElementWires();
}

void Metaball::OnDebugDrawSelected()
{
    Actor::OnDebugDrawSelected();

    if (_field == nullptr)
        return;

    // 选中路径一定执行，线框在这里兜一层，保证选中时可见
    DrawElementWires();

    // 点云：跟 StaticModel 的 SDF 调试开关联动；父变换口径与线框一致（未启用 actor 变换时传 null）
    if (StaticModel::GetShowModelSDF())
    {
        const Transform transform = GetTransform();
        _field->DebugDraw(_useActorTransform ? &transform : nullptr);
    }

    DebugDraw::DrawWireBox(FieldToWorldBounds(_field->GetBounds()), Color::Yellow);
}




#endif

namespace
{
    /// <summary>在 rapidjson 对象里查成员，不存在返回 nullptr。</summary>
    template<int32 N>
    FORCE_INLINE const rapidjson_flax::Value* FindMemberConst(const rapidjson_flax::Value& obj, const char(&name)[N])
    {
        const auto member = obj.FindMember(rapidjson_flax::Value(name, N - 1));
        return member != obj.MemberEnd() ? &member->value : nullptr;
    }
}

void Metaball::Serialize(SerializeStream& stream, const void* otherObj)
{
    // Base
    Actor::Serialize(stream, otherObj);

    SERIALIZE_GET_OTHER_OBJ(Metaball);

    // 手动序列化 Threshold（_field 里的数据）
    stream.JKEY("Threshold");
    stream.Float(GetThreshold());

    stream.JKEY("UseActorTransform");
    stream.Bool(_useActorTransform);

    // 元素数组
    stream.JKEY("Elements");
    stream.StartArray();
    if (_field != nullptr)
    {
        for (const MetaballElement* e : _field->GetElements())
        {
            if (e == nullptr)
                continue;

            stream.StartObject();

            stream.JKEY("Type");
            stream.Int((int32)e->GetType());

            stream.JKEY("Name");
            stream.String(e->Name);

            stream.JKEY("Position");
            stream.Vector3(e->Position);

            stream.JKEY("Rotation");
            stream.Quaternion(e->Rotation);

            stream.JKEY("Scale");
            stream.Vector3(e->Scale);

            stream.JKEY("Stiffness");
            stream.Float(e->Stiffness);

            stream.JKEY("Radius");
            stream.Float(e->GetRadius());

            // 各类型专有尺寸统一写成 Size，Plane/Capsule 未用的轴填 0
            Vector3 size = Vector3::Zero;
            bool hasSize = true;
            switch (e->GetType())
            {
            case MetaballElementType::Cube:
                size = static_cast<const MetaballCube*>(e)->Size;
                break;
            case MetaballElementType::Ellipsoid:
                size = static_cast<const MetaballEllipsoid*>(e)->Size;
                break;
            case MetaballElementType::Plane:
            {
                const auto plane = static_cast<const MetaballPlane*>(e);
                size = Vector3(plane->SizeX, plane->SizeY, 0.0f);
                break;
            }
            case MetaballElementType::Capsule:
                size = Vector3(static_cast<const MetaballCapsule*>(e)->SizeX, 0.0f, 0.0f);
                break;
            default:
                hasSize = false;
                break;
            }
            if (hasSize)
            {
                stream.JKEY("Size");
                stream.Vector3(size);
            }

            stream.EndObject();
        }
    }
    stream.EndArray();
}

void Metaball::Deserialize(DeserializeStream& stream, ISerializeModifier* modifier)
{
    // Base
    Actor::Deserialize(stream, modifier);

    // 读 Threshold
    float Threshold = GetThreshold();
    DESERIALIZE(Threshold);
    SetThreshold(Threshold);

    bool UseActorTransform = _useActorTransform;
    DESERIALIZE(UseActorTransform);
    SetUseActorTransform(UseActorTransform);

    // 读元素数组：整体重建（数据随档保存，不保留旧元素）
    ClearElements();
    const auto elementsMember = SERIALIZE_FIND_MEMBER(stream, "Elements");
    if (elementsMember != stream.MemberEnd() && elementsMember->value.IsArray())
    {
        const auto& elements = elementsMember->value;
        for (int32 i = 0; i < (int32)elements.Size(); i++)
        {
            const auto& obj = elements[i];
            if (!obj.IsObject())
                continue;

            const auto* typeValue = FindMemberConst(obj, "Type");
            if (typeValue == nullptr || !typeValue->IsInt())
                continue;

            MetaballElement* e = AddElement((MetaballElementType)typeValue->GetInt());
            if (e == nullptr)
                continue;

            if (const auto* v = FindMemberConst(obj, "Name"))
                Serialization::Deserialize(const_cast<DeserializeStream&>(*v), e->Name, modifier);
            if (const auto* v = FindMemberConst(obj, "Position"))
                Serialization::Deserialize(const_cast<DeserializeStream&>(*v), e->Position, modifier);
            if (const auto* v = FindMemberConst(obj, "Rotation"))
                Serialization::Deserialize(const_cast<DeserializeStream&>(*v), e->Rotation, modifier);
            if (const auto* v = FindMemberConst(obj, "Scale"))
                Serialization::Deserialize(const_cast<DeserializeStream&>(*v), e->Scale, modifier);
            if (const auto* v = FindMemberConst(obj, "Stiffness"))
                Serialization::Deserialize(const_cast<DeserializeStream&>(*v), e->Stiffness, modifier);

            float radius = e->GetRadius();
            if (const auto* v = FindMemberConst(obj, "Radius"))
                Serialization::Deserialize(const_cast<DeserializeStream&>(*v), radius, modifier);
            e->SetRadius(radius);

            const auto* sizeValue = FindMemberConst(obj, "Size");
            if (sizeValue != nullptr)
            {
                Vector3 size = Vector3::One;
                Serialization::Deserialize(const_cast<DeserializeStream&>(*sizeValue), size, modifier);
                switch (e->GetType())
                {
                case MetaballElementType::Cube:
                    static_cast<MetaballCube*>(e)->Size = size;
                    break;
                case MetaballElementType::Ellipsoid:
                    static_cast<MetaballEllipsoid*>(e)->Size = size;
                    break;
                case MetaballElementType::Plane:
                {
                    const auto plane = static_cast<MetaballPlane*>(e);
                    plane->SizeX = size.X;
                    plane->SizeY = size.Y;
                    break;
                }
                case MetaballElementType::Capsule:
                    static_cast<MetaballCapsule*>(e)->SizeX = size.X;
                    break;
                default:
                    break;
                }
            }
        }
    }
}
