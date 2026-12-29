#include "Metaball.h"
#include "MetaballBall.h"
#include "MetaballCapsule.h"
#include "MetaballEllipsoid.h"
#include "MetaballCube.h"
#include "MetaballPlane.h"
#include "Engine/Level/Scene/Scene.h"
#include "Engine/Serialization/Serialization.h"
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

void Metaball::PrepareIfDirty() const
{
    Metaball* self = const_cast<Metaball*>(this);
    if (!self->_dirty)
        return;

    self->_field->Prepare();          // 遍历元素 e->Prepare()，算 _aabb / _worldAABB，合并 _bounds，建 _grid
    self->_dirty = false;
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

    _dirty = true;
}

void Metaball::OnDisable()
{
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

void Metaball::Serialize(SerializeStream& stream, const void* otherObj)
{
    // Base
    Actor::Serialize(stream, otherObj);

    SERIALIZE_GET_OTHER_OBJ(Metaball);

    // 手动序列化 Threshold（_field 里的数据）
    stream.JKEY("Threshold");
    stream.Float(GetThreshold());
}

void Metaball::Deserialize(DeserializeStream& stream, ISerializeModifier* modifier)
{
    // Base
    Actor::Deserialize(stream, modifier);

    // 读 Threshold
    float Threshold = GetThreshold();
    DESERIALIZE(Threshold);
    SetThreshold(Threshold);
   
    _dirty = true;
}
