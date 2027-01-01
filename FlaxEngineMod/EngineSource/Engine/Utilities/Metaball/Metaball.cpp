#include "Metaball.h"
#include "MetaballBall.h"
#include "MetaballCapsule.h"
#include "MetaballEllipsoid.h"
#include "MetaballCube.h"
#include "MetaballPlane.h"
#include "Engine/Level/Scene/Scene.h"
#include "Engine/Serialization/Serialization.h"
#include "Engine/Particles/MetaballFieldSampler.h"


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
    MetaballFieldSampler::Active = nullptr;
    Delete(_field);
    _field = nullptr;
}


void Metaball::SetThreshold(float value)
{
    if (_field != nullptr)
        _field->Threshold = value;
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
    {
        _field->Elements.Add(elem);
        _dirty = true;
    }
    return elem;
}

bool Metaball::RemoveElement(int32 index)
{
    if (index < 0 || index >= _field->Elements.Count())
        return false;

    MetaballElement* elem = _field->Elements[index];
    _field->Elements.RemoveAt(index);
    Delete(elem);
    _dirty = true;
    return true;
}

bool Metaball::RemoveElement(MetaballElement* element)
{
    if (!element)
        return false;

    const int32 index = _field->Elements.Find(element);
    if (index == -1)
        return false;

    _field->Elements.RemoveAt(index);
    Delete(element);
    _dirty = true;
    return true;
}

void Metaball::ClearElements()
{
    for (auto* elem : _field->Elements)
        Delete(elem);
    _field->Elements.Clear();
    _dirty = true;
}

int32 Metaball::GetElementCount() const
{
    return _field->Elements.Count();
}

MetaballElement* Metaball::GetElement(int32 index) const
{
    if (index < 0 || index >= _field->Elements.Count())
        return nullptr;
    return _field->Elements[index];
}

void Metaball::MarkDirty()
{
    _dirty = true;
}

// ==================== 查询 ====================
#include "MetaballFieldGpuSource.h"

static MetaballFieldGpuSource _gpuSource;

void Metaball::PrepareIfDirty() const
{
    Metaball* self = const_cast<Metaball*>(this);
    if (!self->_dirty)
        return;

    self->_field->Prepare();          // 遍历元素 e->Prepare()，算 _aabb / _worldAABB，合并 _bounds，建 _grid
    self->_dirty = false;

    _gpuSource.SetField(self->_field);
    MetaballFieldSampler::Active = &_gpuSource;
}

bool Metaball::IsInside(const Vector3& worldPoint) const
{
    PrepareIfDirty();
    return _field->IsInside(worldPoint);
}

float Metaball::EvaluateField(const Vector3& worldPoint) const
{
    PrepareIfDirty();
    return _field->EvaluateField(worldPoint);
}

const MetaballField* Metaball::GetField() const
{
    PrepareIfDirty();
    return _field;
}

// ==================== Actor ====================

void Metaball::OnEnable()
{
    Actor::OnEnable();

    // 进场景即准备好：元素数据反序列化完成后立即建 AABB/网格，并把场挂给粒子采样
    _dirty = true;
    PrepareIfDirty();
}

void Metaball::OnDisable()
{
    // 失活时把场从粒子采样上摘掉（只有指向自己时才摘，避免覆盖别人的场）
    if (MetaballFieldSampler::Active == &_gpuSource)
        MetaballFieldSampler::Active = nullptr;

    Actor::OnDisable();
}

void Metaball::OnTransformChanged()
{
    Actor::OnTransformChanged();

    // 语义：元素的 Position/Rotation/Scale 是世界坐标，Actor 的 Transform 不参与场计算。
    // 如果希望 Actor Transform 整体作用于 metaball，需要在这里对每个元素做变换并 MarkDirty()。
}

#if USE_EDITOR
BoundingBox Metaball::GetEditorBox() const
{
    PrepareIfDirty();
    return _field->GetBounds();
}

void Metaball::DrawElementWires()
{
    if (_field == nullptr || _field->Elements.IsEmpty())
        return;

    PrepareIfDirty();

    const Transform parentTransform = GetTransform();
    for (const MetaballElement* elem : _field->Elements)
    {
        if (elem != nullptr)
            elem->DebugDraw(&parentTransform, _field->Threshold);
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

    // 点云：跟 StaticModel 的 SDF 调试开关联动
    if (StaticModel::GetShowModelSDF())
        _field->DebugDraw(&GetTransform());

    DebugDraw::DrawWireBox(_field->GetBounds(), Color::Yellow);
}




#endif

namespace
{
    /// <summary>在 rapidjson 对象里查成员，不存在返回 nullptr。</summary>
    template<int32 N>
    FORCE_INLINE const rapidjson_flax::Value* FindMemberConst(const rapidjson_flax::Value& obj, const char (&name)[N])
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

    // 元素数组
    stream.JKEY("Elements");
    stream.StartArray();
    if (_field != nullptr)
    {
        for (const MetaballElement* e : _field->Elements)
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

    _dirty = true;
}

